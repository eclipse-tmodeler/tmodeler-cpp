/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include <algorithm>
#include <array>
#include <mutex>
#include <stdexcept>
#include <unordered_map>

#include "core/Tclass.h"
#include "field/advanced/ListFieldGb.h"
#include "field/advanced/ModelFieldGb.h"
#include "field/utils/TDeepLink.h"
#include "model/TBaseModel.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

namespace {

/** Objets lus par une même requête. */
constexpr std::size_t PACK = 400;

/** Tenu le temps de poser l'objet lu dans son champ, jamais pendant la lecture. */
std::mutex& publishing(const void* field) {
    static auto* all = new std::array<std::mutex, 16>();
    return (*all)[(reinterpret_cast<std::uintptr_t>(field) >> 5) % all->size()];
}

/** Faut-il suivre ce lien, et sur combien de niveaux ? 0 : non. */
int levels(signed char follow, bool linked, int left, bool anyway) {
    if (anyway) return TDeepLink::left();
    if (follow == 0 || (follow < 0 && !linked)) return 0;
    return std::min(TDeepLink::left(), left);
}

TmsGb* managerOf(const BaseField& f) {
    const Tclass* c = f.getTargetModel();
    return c ? c->manager() : nullptr;
}

/** Les nombres entiers écrits dans `[901,-3]`. */
std::vector<std::int64_t> keysOf(const std::string& text) {
    std::vector<std::int64_t> r;
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); i++) {
        const char c = text[i];
        if (quoted) {
            if (c == '\\') i++;
            else if (c == '"') quoted = false;
        }
        else if (c == '"') quoted = true;
        else if (c == '[' || c == '{') depth++;
        else if (c == ']' || c == '}') depth--;
        else if (depth == 1 && (c == '-' || (c >= '0' && c <= '9'))) {
            std::size_t n = i + 1;
            while (n < text.size() && text[n] >= '0' && text[n] <= '9') n++;
            if (n < text.size() && (text[n] == '.' || text[n] == 'e' || text[n] == 'E')) { while (n < text.size() && text[n] != ',' && text[n] != ']') n++; }
            else if (n - i > (c == '-' ? 1u : 0u) && n - i < 20) r.push_back(std::stoll(text.substr(i, n - i)));
            i = n - 1;
        }
    }
    return r;
}

} // namespace

// ---------------------------------------------------------------- un lien

ModelFieldGb::ModelFieldGb(const ModelFieldGb& o) : BaseField(o), _follow(o._follow), _linked(o._linked), _left(o._left) { know(o); }

ModelFieldGb::ModelFieldGb(ModelFieldGb&& o) noexcept : BaseField(std::move(o)), _follow(o._follow), _linked(o._linked), _left(o._left) { know(o); }

ModelFieldGb& ModelFieldGb::operator=(const ModelFieldGb& o) {
    if (this == &o) return *this;
    BaseField::operator=(o);
    if (whole(o)) linked(o._linked, o._left);
    know(o);
    return *this;
}

ModelFieldGb& ModelFieldGb::operator=(ModelFieldGb&& o) noexcept {
    if (this == &o) return *this;
    BaseField::operator=(std::move(o));
    if (whole(o)) linked(o._linked, o._left);
    know(o);
    return *this;
}

void ModelFieldGb::know(const ModelFieldGb& o) {
    const Found f = o._found.load(std::memory_order_acquire);
    _loaded = o._loaded;
    _item = f == KNOWN ? o._item : nullptr;
    _found.store(f, std::memory_order_release);
}

void ModelFieldGb::forget() {
    _item = nullptr;
    _found.store(UNKNOWN, std::memory_order_release);
}

std::int64_t ModelFieldGb::ref() const {
    const std::int64_t key = dep();
    if (key < 0) return -key;
    const std::shared_ptr<TBaseModel> it = key > 0 ? known() : held();
    return it ? it->_id.get() : 0;
}

std::int64_t ModelFieldGb::dep() const {
    const auto* v = std::get_if<std::int64_t>(&_value);
    return v ? *v : 0;
}

void ModelFieldGb::setValue(Tany v) {
    if (std::holds_alternative<std::string>(v)) v = asNumber(v);
    if (const auto* d = std::get_if<double>(&v)) v = static_cast<std::int64_t>(*d);
    const auto* key = std::get_if<std::int64_t>(&v);
    _value = key && *key != 0 ? Tany(*key) : Tany();
    _loaded = false;
    forget();
}

std::shared_ptr<TBaseModel> ModelFieldGb::held() const { return _found.load(std::memory_order_acquire) == KNOWN ? _item : nullptr; }

std::shared_ptr<TBaseModel> ModelFieldGb::item() const { return follow(false); }

std::shared_ptr<TBaseModel> ModelFieldGb::follow(bool anyway) const {
    const Found found = _found.load(std::memory_order_acquire);
    if (found == KNOWN) return _item;
    const std::int64_t key = dep();
    if (key == 0 || (found == MISSING && !anyway)) return nullptr;
    const int left = levels(_follow, _linked, _left, anyway);
    TmsGb* tms = left > 0 ? managerOf(*this) : nullptr;
    if (!tms) return nullptr;
    std::shared_ptr<TBaseModel> r;
    try {
        r = TDeepLink::descend(left, [&] { return key > 0 ? tms->oneById(key) : tms->oneByKey(-key); });
    }
    catch (const std::exception&) {
        return nullptr;                                     // lien cassé : la lecture de l'objet qui le porte ne doit pas échouer
    }
    std::lock_guard<std::mutex> g(publishing(this));
    if (_found.load(std::memory_order_relaxed) == KNOWN) return _item;
    if (r) _item = r;
    _found.store(r ? KNOWN : MISSING, std::memory_order_release);
    return r;
}

std::shared_ptr<TBaseModel> ModelFieldGb::orBlank() const {
    if (auto r = follow(false)) return r;
    std::lock_guard<std::mutex> g(publishing(this));
    if (!_item) {
        _item = std::static_pointer_cast<TBaseModel>(getTargetModel()->create());
        _item->null(true);
    }
    return _item;
}

void ModelFieldGb::cite(std::shared_ptr<TBaseModel> v) {
    if (!v) { blank(); return; }
    const std::int64_t key = v->sKey();
    _value = key == 0 ? Tany() : Tany(key);
    _cleared = _loaded = false;
    _item = std::move(v);
    _found.store(KNOWN, std::memory_order_release);
}

bool ModelFieldGb::take() {
    const auto v = held();
    if (!v) return true;
    const std::int64_t key = v->sKey();
    if (key == 0) return false;
    _value = key;
    return true;
}

void ModelFieldGb::refresh() { if (dep() != 0) forget(); }

void ModelFieldGb::resolveDeepLink() {
    if (dep() == 0) return;
    forget();
    follow(true);
}

bool ModelFieldGb::linkedTo(const Tclass& c) const {
    const Tclass* t = getTargetModel();
    return t && t->equals(c);
}

// ---------------------------------------------------------------- une liste de liens

ListFieldGb::ListFieldGb(const ListFieldGb& o) : BaseField(o), _follow(o._follow), _linked(o._linked), _left(o._left) { know(o); }

ListFieldGb::ListFieldGb(ListFieldGb&& o) noexcept : BaseField(std::move(o)), _follow(o._follow), _linked(o._linked), _left(o._left) { know(o); }

ListFieldGb& ListFieldGb::operator=(const ListFieldGb& o) {
    if (this == &o) return *this;
    BaseField::operator=(o);
    if (whole(o)) linked(o._linked, o._left);
    know(o);
    return *this;
}

ListFieldGb& ListFieldGb::operator=(ListFieldGb&& o) noexcept {
    if (this == &o) return *this;
    BaseField::operator=(std::move(o));
    if (whole(o)) linked(o._linked, o._left);
    know(o);
    return *this;
}

void ListFieldGb::know(const ListFieldGb& o) {
    const bool asked = o._asked.load(std::memory_order_acquire);
    _origin = o._origin;
    std::atomic_store(&_all, std::atomic_load(&o._all));
    _asked.store(asked, std::memory_order_release);
}

std::shared_ptr<ListFieldGb::All> ListFieldGb::all() const {
    if (auto r = std::atomic_load(&_all)) return r;
    auto fresh = std::make_shared<All>();
    if (const auto* text = std::get_if<std::string>(&_value)) for (std::int64_t key : keysOf(*text)) fresh->push_back({ key, nullptr });
    std::shared_ptr<All> before;
    return std::atomic_compare_exchange_strong(&_all, &before, fresh) ? fresh : before;
}

ListFieldGb::All& ListFieldGb::edited() {
    std::shared_ptr<All> r = all();
    if (r.use_count() > 2) {                                // elle sert aussi à une copie de cet objet
        r = std::make_shared<All>(*r);
        std::atomic_store(&_all, r);
    }
    return *r;
}

void ListFieldGb::write(const All& all) {
    std::string text = "[";
    for (const Cited& c : all) if (c.key != 0) text += (text.size() == 1 ? "" : ",") + std::to_string(c.key);
    _value = text + "]";
    _cleared = false;
    if (_origin == Origin::LOADED) _origin = Origin::CHANGED;
}

bool ListFieldGb::empty() const {
    if (!std::atomic_load(&_all)) if (const auto* text = std::get_if<std::string>(&_value)) if (*text == "[]") return true;
    return all()->empty();
}

void ListFieldGb::setValue(Tany v) {
    auto* text = std::get_if<std::string>(&v);
    const std::size_t at = text ? text->find_first_not_of(" \t\r\n") : std::string::npos;
    _value = at != std::string::npos && (*text)[at] == '[' ? std::move(*text) : std::string("[]");
    std::atomic_store(&_all, std::shared_ptr<All>());
    _asked.store(false, std::memory_order_release);
    _origin = Origin::GIVEN;
}

KeysType ListFieldGb::ids() const {
    KeysType r;
    for (const Cited& c : *all()) if (c.key != 0) r.push_back(c.key);
    return r;
}

std::optional<std::int64_t> ListFieldGb::min() const {
    const KeysType all = ids();
    return all.empty() ? std::nullopt : std::optional<std::int64_t>(*std::min_element(all.begin(), all.end()));
}

std::optional<std::int64_t> ListFieldGb::max() const {
    const KeysType all = ids();
    return all.empty() ? std::nullopt : std::optional<std::int64_t>(*std::max_element(all.begin(), all.end()));
}

std::optional<std::int64_t> ListFieldGb::inf() const { const auto v = min(); return v ? std::optional<std::int64_t>(*v - 1) : v; }
std::optional<std::int64_t> ListFieldGb::sup() const { const auto v = max(); return v ? std::optional<std::int64_t>(*v + 1) : v; }

void ListFieldGb::read(bool anyway) const {
    if (_asked.load(std::memory_order_acquire) && !anyway) return;
    const std::shared_ptr<All> now = all();
    const auto wanted = [&](const Cited& c) { return c.key != 0 && (anyway || !c.object); };
    if (std::none_of(now->begin(), now->end(), wanted)) return;
    const int left = isOnDemand() ? std::max(1, TDeepLink::left()) : levels(_follow, _linked, _left, anyway);
    TmsGb* tms = left > 0 ? managerOf(*this) : nullptr;
    if (!tms) return;

    KeysType served, own;
    for (const Cited& c : *now) if (wanted(c)) (c.key > 0 ? served : own).push_back(c.key > 0 ? c.key : -c.key);
    std::unordered_map<std::int64_t, Item> found;           // par clé signée
    try {
        TDeepLink::descend(left, [&] {
            for (std::size_t i = 0; i < served.size(); i += PACK)
                for (Item& v : tms->manyByIds(KeysType(served.begin() + i, served.begin() + std::min(served.size(), i + PACK)))) found[v->id.get()] = v;
            for (std::size_t i = 0; i < own.size(); i += PACK)
                for (Item& v : tms->manyByKeys(KeysType(own.begin() + i, own.begin() + std::min(own.size(), i + PACK)))) found[-v->_id.get()] = v;
        });
    }
    catch (const std::exception&) {
        return;                                             // comme pour un lien simple
    }
    auto next = std::make_shared<All>(*now);
    for (Cited& c : *next) if (wanted(c)) {
        const auto it = found.find(c.key);
        c.object = it == found.end() ? nullptr : it->second;
    }
    std::shared_ptr<All> before = now;
    std::atomic_compare_exchange_strong(&_all, &before, next);
    _asked.store(true, std::memory_order_release);
}

std::vector<ListFieldGb::Item> ListFieldGb::held() const {
    std::vector<Item> r;
    for (const Cited& c : *all()) if (c.object) r.push_back(c.object);
    return r;
}

std::vector<ListFieldGb::Item> ListFieldGb::items() const {
    read(false);
    return held();
}

bool ListFieldGb::unread() const {
    if (_asked.load(std::memory_order_acquire)) return false;
    const auto now = all();
    return std::any_of(now->begin(), now->end(), [](const Cited& c) { return !c.object; });
}

std::size_t ListFieldGb::spot(const All& all, int index, bool insert) const {
    if (unread()) return insert && index == static_cast<int>(all.size()) ? all.size() : placeOf(index, all.size());
    std::vector<std::size_t> known;
    for (std::size_t i = 0; i < all.size(); i++) if (all[i].object) known.push_back(i);
    return insert && index == static_cast<int>(known.size()) ? all.size() : known[placeOf(index, known.size())];
}

void ListFieldGb::add(Item v) {
    if (!v) return;
    if (v->isServed()) remove(*v);
    All& now = edited();
    const std::int64_t key = v->sKey();
    now.push_back({ key, std::move(v) });
    write(now);
}

void ListFieldGb::add(int index, Item v) {
    if (!v) return;
    All& now = edited();
    const std::int64_t key = v->sKey();
    now.insert(now.begin() + static_cast<std::ptrdiff_t>(spot(now, index, true)), { key, std::move(v) });
    write(now);
}

void ListFieldGb::set(int index, Item v) {
    if (!v) return;
    All& now = edited();
    const std::int64_t key = v->sKey();
    now[spot(now, index, false)] = { key, std::move(v) };
    write(now);
}

bool ListFieldGb::remove(const TBaseModel& v) {
    All& now = edited();
    const std::int64_t id = v.id.get(), own = v._id.get();
    const auto it = std::find_if(now.begin(), now.end(), [&](const Cited& c) {
        return (c.key > 0 && c.key == id) || (c.key < 0 && -c.key == own) || (c.object && *c.object == v);
    });
    if (it == now.end()) return false;
    now.erase(it);
    write(now);
    return true;
}

ListFieldGb::Item ListFieldGb::removeAt(int index) {
    read(false);
    if (unread()) throw std::logic_error("liste lue sans ses objets : les lire d'abord (resolveDeepLink)");
    All& now = edited();
    const auto it = now.begin() + static_cast<std::ptrdiff_t>(spot(now, index, false));
    Item r = it->object;
    now.erase(it);
    write(now);
    return r;
}

void ListFieldGb::put(const std::vector<Item>& items) {
    auto next = std::make_shared<All>();
    for (const Item& v : items) if (v) next->push_back({ v->sKey(), v });
    std::atomic_store(&_all, next);
    _asked.store(true, std::memory_order_release);
    write(*next);
}

bool ListFieldGb::take() {
    const auto now = all();
    const auto moved = [](const Cited& c) { return c.object && c.object->sKey() != c.key; };
    if (std::any_of(now->begin(), now->end(), [](const Cited& c) { return c.object && c.object->sKey() == 0; })) return false;
    if (std::none_of(now->begin(), now->end(), moved)) return true;
    All& mine = edited();
    const Origin before = _origin;
    for (Cited& c : mine) if (moved(c)) c.key = c.object->sKey();
    write(mine);
    _origin = before;
    return true;
}

void ListFieldGb::clearLocalLinks() {
    All& now = edited();
    now.erase(std::remove_if(now.begin(), now.end(), [](const Cited& c) { return c.key <= 0; }), now.end());
    write(now);
}

void ListFieldGb::refresh() {
    All& now = edited();
    for (Cited& c : now) if (c.key != 0) c.object = nullptr;
    _asked.store(false, std::memory_order_release);
}

void ListFieldGb::resolveDeepLink() { read(true); }

bool ListFieldGb::linkedTo(const Tclass& c) const {
    const Tclass* t = getTargetModel();
    return t && t->equals(c);
}

Tx ListFieldGb::containsKey(std::int64_t key) const {
    const std::string k = std::to_string(key);              // la colonne contient les clés signées : [901,-3]
    const auto one = [&](const std::string& pattern) { return Tx(this, Top::Like, Tany(pattern)); };
    return one("%[" + k + "]%") || one("%," + k + "]%") || one("%[" + k + ",%") || one("%," + k + ",%");
}

} // namespace ai::tambo::tmodeler
