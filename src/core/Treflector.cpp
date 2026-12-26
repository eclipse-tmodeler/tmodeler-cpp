/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Treflector.h"

#include <atomic>
#include <cctype>
#include <stdexcept>
#include <unordered_map>

#include "core/TclassName.h"
#include "core/TobGb.h"
#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

namespace {

std::atomic<int> open{0};                       // lu avant la variable de fil, bien plus lente sur certains compilateurs
thread_local Treleve* current = nullptr;

} // namespace

Treleve::Treleve() : _before(current) {
    current = this;
    open.fetch_add(1, std::memory_order_relaxed);
}

Treleve::~Treleve() { stop(); }

void Treleve::stop() {
    if (!_open) return;
    _open = false;
    current = _before;
    open.fetch_sub(1, std::memory_order_relaxed);
}

void Treleve::note(const void* field, std::size_t size, const std::type_info& type, const void* from) {
    if (open.load(std::memory_order_relaxed) == 0) return;
    if (current) current->_seen.push_back({ static_cast<const char*>(field), size, &type, from });
}

const void* Treleve::origin(const void* field) const {
    for (auto one = _seen.rbegin(); one != _seen.rend(); ++one) if (one->begin == field && one->from) field = one->from;
    return field;
}

Tclass& Treflector::bind(Tclass& c, TobGb& o) {
    if (c._attrs.empty()) return c;
    const BaseField& first = c._attrs.front().of(o);
    if (first._bound && first._attr == &c._attrs.front()) return c;
    for (const Tattr& a : c._attrs) {
        BaseField& f = a.of(o);
        f._attr = &a;
        f._bound = true;
    }
    return c;
}

void Treflector::seal(Tclass& c, std::unique_ptr<TobGb> prototype, const char* begin, std::size_t size, const Treleve& releve) {
    TobGb& o = *prototype;
    c._prototype = std::move(prototype);
    c._size = size;
    c._start = reinterpret_cast<const char*>(&o) - begin;
    const std::string name = c.name();
    {
        std::string n = c._package.empty() ? name : c._package + "." + name;
        for (char& ch : n) if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_') ch = '_';
        c._modelName = std::move(n);
    }

    std::unordered_map<const char*, std::string> known;          // les champs cités, par leur adresse dans ce premier objet
    if (c._super) for (const Tattr& a : c._super->_attrs) {
        c._attrs.push_back(a);
        c._attrs.back()._inherited = true;
        known[reinterpret_cast<const char*>(&a.of(o))] = a.name;
    }
    for (const Tclass* s = c._super; s; s = s->_super) for (const Tentry& e : s->_entries) {
        if (e.ignored) known[reinterpret_cast<const char*>(&o) + (reinterpret_cast<const char*>(e.second) - reinterpret_cast<const char*>(s->_prototype.get()))] = e.first;
    }
    for (const Tentry& e : c._entries) {
        const char* at = reinterpret_cast<const char*>(e.second);
        if (!known.emplace(at, e.first).second) throw std::logic_error("TModeler : " + name + " : le champ « " + e.first + " » est cité deux fois dans TM_SCHEMA.");
        if (e.ignored) continue;
        for (const Tattr& a : c._attrs) if (a.name == e.first) throw std::logic_error("TModeler : " + name + " : deux champs portent le nom « " + e.first + " ».");
        Tattr a;
        a.name = e.first;
        a._place = at - reinterpret_cast<const char*>(&o);
        c._attrs.push_back(std::move(a));
    }

    std::string before;
    for (const Treleve::Seen& f : releve.seen()) {
        if (f.begin < begin || f.begin >= begin + size) continue;                                  // un autre objet
        bool inside = false;
        for (const Treleve::Seen& g : releve.seen()) inside = inside || (g.begin <= f.begin && f.begin < g.begin + g.size && g.size > f.size);
        if (inside) continue;                                                                      // un champ rangé dans un champ
        const auto it = known.find(f.begin);
        if (it != known.end()) { before = it->second; continue; }
        throw std::logic_error("TModeler : " + name + " : le " + className(*f.type) + " déclaré " + (before.empty() ? "en premier" : "juste après « " + before + " »")
            + " n'est pas dans TM_SCHEMA : il ne serait jamais enregistré. Ajoute TF(...), ou TM_IGNORE(...) si c'est voulu.");
    }

    for (std::size_t i = 0; i < c._attrs.size(); i++) {
        Tattr& a = c._attrs[i];
        a._owner = &c;
        c._byName[a.name] = i;
        c._byPlace[a._place] = i;
    }
    bind(c, o);
    for (const Tattr& a : c._attrs) {
        const BaseField& f = a.of(o);
        c._hasGeo = c._hasGeo || f.isGeo();
        if (f.link()) c._links.push_back(&a);
        if (f.links()) c._lists.push_back(&a);
    }
}

} // namespace ai::tambo::tmodeler
