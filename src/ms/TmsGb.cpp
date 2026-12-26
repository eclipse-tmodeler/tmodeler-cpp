/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/TmsGb.h"
#include <algorithm>
#include <cctype>
#include <regex>
#include <stdexcept>
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "extension/synchronization/core/TServerConfigBase.h"
#include "field/utils/TDeepLink.h"
#include "model/TBaseModel.h"
#include "modeler/TModeler.h"
#include "ms/data/TmsAdapter.h"

namespace ai::tambo::tmodeler {

namespace {

/** Clés lues par une même requête : au-delà, le texte SQL devient trop long pour la base. */
constexpr std::size_t PACK = 5000;

} // namespace

// ---------------------------------------------------------------- sa table

std::shared_ptr<Tdb> TmsGb::db() const { return TModeler::getInstance().home(*modelClass()); }

bool TmsGb::ready() const {
    TModeler& tm = TModeler::getInstance();
    if (!tm.hasDb()) return false;
    for (std::size_t i = 0; i < _count; i++) if (!TmsAdapter::prepare(core(i), *tm.home(core(i).klass()))) return false;
    return true;
}

bool TmsGb::exists() const { return ready() && db()->tableExists(name()); }
int TmsGb::size() const { return ready() ? db()->tableSize(name()) : 0; }
bool TmsGb::isNotEmpty() const { return ready() && db()->tableNotEmpty(name()); }

std::vector<std::vector<std::string>> TmsGb::allFieldsKeys() const {
    ready();
    std::vector<std::vector<std::string>> all;
    for (std::size_t i = 0; i < _count; i++) all.push_back(modelClass(i)->fieldsKeys());
    return all;
}

std::vector<TtableField> TmsGb::tableFields() const { ready(); return TmsAdapter::columns(*modelClass()); }

std::vector<std::vector<TtableField>> TmsGb::tableAllFields() const {
    ready();
    std::vector<std::vector<TtableField>> all;
    for (std::size_t i = 0; i < _count; i++) all.push_back(TmsAdapter::columns(*modelClass(i)));
    return all;
}

bool TmsGb::clear() const {
    if (!exists()) return false;
    // Ensemble : la table n'est jamais absente pour les autres, et les abonnés sont prévenus quand elle est de nouveau là, vide.
    return TdbAtomic::once([&] { return db()->dropTable(name(), {}) && ready(); });
}

std::int64_t TmsGb::avid() const {
    std::int64_t max = 0;
    if (ready()) db()->executeQuery("SELECT MAX(id) FROM " + name(), {}, [&](const Trow& row) {
        const Tany v = row.cell(0);
        if (const auto* n = std::get_if<std::int64_t>(&v)) max = *n;
    });
    return max + 1;
}

TqResult TmsGb::query(const std::string& sql) const {
    std::string text = sql;
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    TqResult r;
    ready();
    if (text.find("SELECT") != std::string::npos) r.data = db()->executeQuery(sql);
    else if (!db()->executeSQL(sql)) r.status = TqResult::TStatus::NOT_FOUND;
    return r;
}

// ---------------------------------------------------------------- ses abonnés

/** Avant la première base, ils sont gardés, et suivent la table dès qu'elle est prête. */
std::shared_ptr<TModelCallback> TmsGb::callbacks() const {
    if (auto mine = core().callbacks()) return mine;
    auto mine = core().callbacks(true);
    if (ready()) db()->addObserver(name(), mine);
    return mine;
}

void TmsGb::addObserver(const std::shared_ptr<TModelObserver>& observer) const { if (ready()) db()->addObserver(name(), observer); }
void TmsGb::removeObserver(const std::shared_ptr<TModelObserver>& observer) const { if (ready()) db()->removeObserver(name(), observer); }

// ---------------------------------------------------------------- une requête

std::shared_ptr<Tquery> TmsGb::open() const {
    if (_query) return _query;
    auto q = std::make_shared<Tquery>();
    for (std::size_t i = 0; i < _count; i++) q->names.push_back(core(i).table());
    q->builder.from(q->names[0]);
    return q;
}

std::shared_ptr<Tquery> TmsGb::open(Items items) const {
    auto q = std::make_shared<Tquery>();
    if (_query) {
        q->join = _query->join;
        q->lazy = _query->lazy;
        q->deepLink = _query->deepLink;
        q->flow = _query->flow;
        q->feature = _query->feature;
    }
    for (const TBaseModel* item : items) {                  // deux variables du même modèle : la seconde s'appelle `<table>_2`
        const std::string& table = item->clazz().modelName();
        std::string name = table;
        for (int n = 2; std::find(q->names.begin(), q->names.end(), name) != q->names.end(); n++) name = table + "_" + std::to_string(n);
        q->names.push_back(name);
    }
    q->builder.from(q->names[0]);
    q->items = std::move(items);
    return q;
}

std::shared_ptr<Tquery> TmsGb::openOwned() const {
    if (_query && !_query->items.empty()) return _query;
    std::vector<std::shared_ptr<TBaseModel>> mine;
    Items items;
    for (std::size_t i = 0; i < _count; i++) {
        mine.push_back(std::static_pointer_cast<TBaseModel>(core(i).klass().create()));
        items.push_back(mine.back().get());
    }
    std::shared_ptr<Tquery> q = _query;
    if (q) q->items = std::move(items);
    else q = open(std::move(items));
    q->owned = std::move(mine);
    return q;
}

Tquery::Stray TmsGb::stray(const Tquery& q) const {
    return [this, &q](const Tattr* f) {
        // Sans variable (`Client::tms.filter(cl.name == "Ana")`) : un champ de ce modèle, d'où qu'il vienne.
        const Tclass& mine = *modelClass();
        if (q.items.empty() && f && (mine.descendsFrom(f->owner()) >= 0 || f->owner().descendsFrom(mine) >= 0)) return q.names[0] + "." + f->name;
        throw std::invalid_argument(mine.name() + (f ? ", " + f->name : "") + " : ce champ n'est pas celui d'une variable de la requête. Donne l'objet qui le porte : with(objet).filter(…)");
    };
}

void TmsGb::plain(Tquery& q, const Tx& tx) const {
    const std::string text = q.placed(tx, stray(q)).toScript();
    if (tx.isAggr()) q.builder.having(text);
    else q.builder.where(text, q.placed(tx, stray(q), true).toScript());
}

void TmsGb::arrange(Tquery& q, const Tx& tx, bool whole) const {
    if (tx.empty()) return;
    const auto missing = [&](const Tx& x) {
        std::vector<int> r;
        for (int i : q.cited(x)) if (!q.builder.has(q.names[static_cast<std::size_t>(i)])) r.push_back(i);
        return r;
    };
    if (missing(tx).empty()) { plain(q, tx); return; }
    std::vector<Tx> left = tx.parts();
    while (true) {
        int added = -1;                                     // la prochaine table : celle qu'une condition relie à une table déjà là
        for (const Tx& x : left) {
            const std::vector<int> out = missing(x);
            if (out.size() == 1 && q.cited(x).size() > 1) { added = out[0]; break; }
        }
        if (added < 0) break;
        Tx on;
        std::vector<Tx> rest;
        for (Tx& x : left) {
            const std::vector<int> out = missing(x);
            const bool about = out.size() == 1 && out[0] == added;
            if (whole ? about || out.empty() : about && q.cited(x).size() > 1) on = std::move(on) && std::move(x);
            else rest.push_back(std::move(x));
        }
        const std::size_t i = static_cast<std::size_t>(added);
        q.builder.join(q.join, q.items[i]->clazz().modelName(), q.names[i], q.placed(on, stray(q), false, added).toScript(), q.placed(on, stray(q), true, added).toScript());
        left = std::move(rest);
    }
    for (const Tx& x : left) {
        const std::vector<int> out = missing(x);
        if (!out.empty()) {
            const std::string who = q.items[static_cast<std::size_t>(out[0])]->clazz().name();
            throw std::invalid_argument(who + " : sa table n'est pas encore dans la requête. Écris d'abord son lien avec " + modelClass()->name());
        }
        plain(q, x);
    }
}

void TmsGb::where(Tquery& q, const Tx& tx) const { arrange(q, tx, false); }
void TmsGb::merging(Tquery& q, const Tx& tx) const { arrange(q, tx, true); }

void TmsGb::sort(Tquery& q, const std::vector<Tx>& all) const {
    std::vector<Tx> criteria;
    for (const Tx& tx : all) for (const Tx& part : tx.parts()) if (!part.empty()) criteria.push_back(q.placed(part, stray(q)));
    q.builder.sort(criteria);
}

void TmsGb::group(Tquery& q, const std::vector<const BaseField*>& fields) const {
    for (const BaseField* f : fields) q.builder.addGroupBy(q.column(f, f->attr(), stray(q)));
}

// ---------------------------------------------------------------- la lire

bool TmsGb::read(Tquery& q, const Fresh& fresh) const {
    const std::shared_ptr<Tdb> base = db();
    if (!ready()) return false;
    std::vector<std::string> columns;
    std::vector<char> here(_count, 0);                      // une variable dont la table n'est pas dans la requête n'a rien à lire
    for (std::size_t i = 0; i < _count; i++) {
        const std::string& name = q.names[i];
        here[i] = q.builder.has(name);
        if (here[i]) columns.push_back(name == core(i).table() ? core(i).shape().columns : TmsCore::columns(core(i).klass(), name));
    }
    const int left = TDeepLink::left();
    std::vector<TBaseModel*> parts(_count, nullptr);
    return base->executeQuery(q.builder.buildSQL(columns), {}, [&](const Trow& row) {
        fresh(parts.data());
        int at = 0;
        for (std::size_t i = 0; i < _count; i++) {
            if (here[i]) at = TmsAdapter::load(row, at, *parts[i], q.deepLink, left);
            else parts[i]->null(true);
        }
    });
}

bool TmsGb::fill(TBaseModel& item, std::int64_t key, bool byId) const {
    const std::shared_ptr<Tdb> base = db();
    if (!ready()) return false;
    bool found = false;
    const TmsCore::Shape& shape = core().shape();
    base->executeQuery(byId ? shape.byId : shape.byKey, { Tany(key) }, [&](const Trow& row) {
        if (!found) TmsAdapter::load(row, 0, item, _query ? _query->deepLink : true, TDeepLink::left());
        found = true;
    });
    return found;
}

bool TmsGb::edge(TBaseModel& item, bool start, int skip) const {
    const std::shared_ptr<Tdb> base = db();
    if (!ready()) return false;
    bool found = false;
    base->executeQuery("SELECT " + core().shape().columns + " FROM " + name() + " ORDER BY " + name() + "._id " + (start ? "ASC" : "DESC") + " LIMIT 1 OFFSET " + std::to_string(skip), {},
        [&](const Trow& row) { TmsAdapter::load(row, 0, item, true, TDeepLink::left()); found = true; });
    return found;
}

std::shared_ptr<TBaseModel> TmsGb::oneByKey(std::int64_t key) const {
    auto item = std::static_pointer_cast<TBaseModel>(modelClass()->create());
    return fill(*item, key) ? item : nullptr;
}

std::shared_ptr<TBaseModel> TmsGb::oneById(std::int64_t id) const {
    auto item = std::static_pointer_cast<TBaseModel>(modelClass()->create());
    return fill(*item, id, true) ? item : nullptr;
}

void TmsGb::many(const KeysType& keys, bool byId, const Fresh& fresh) const {
    if (keys.empty()) return;
    const std::shared_ptr<Tdb> base = db();
    if (!ready()) return;
    const std::string& table = name();
    KeysType all = keys;
    if (all.size() > PACK) std::sort(all.begin(), all.end());
    const int left = TDeepLink::left();
    TBaseModel* part = nullptr;
    for (std::size_t i = 0; i < all.size(); i += PACK) {
        std::string sql = "SELECT " + core().shape().columns + " FROM " + table + " WHERE " + table + (byId ? ".id IN (" : "._id IN (");
        for (std::size_t j = i; j < std::min(all.size(), i + PACK); j++) sql += (j > i ? ", " : "") + std::to_string(all[j]);
        base->executeQuery(sql + ") ORDER BY " + table + "._id", {}, [&](const Trow& row) {
            fresh(&part);
            TmsAdapter::load(row, 0, *part, _query ? _query->deepLink : true, left);
        });
    }
}

std::vector<std::shared_ptr<TBaseModel>> TmsGb::manyByKeys(const KeysType& keys) const {
    std::vector<std::shared_ptr<TBaseModel>> all;
    many(keys, false, [&](TBaseModel** part) {
        all.push_back(std::static_pointer_cast<TBaseModel>(modelClass()->create()));
        *part = all.back().get();
    });
    return all;
}

std::vector<std::shared_ptr<TBaseModel>> TmsGb::manyByIds(const KeysType& ids) const {
    std::vector<std::shared_ptr<TBaseModel>> all;
    many(ids, true, [&](TBaseModel** part) {
        all.push_back(std::static_pointer_cast<TBaseModel>(modelClass()->create()));
        *part = all.back().get();
    });
    return all;
}

// ---------------------------------------------------------------- pour le serveur

namespace {

/** [from], un mot entier du texte, devient [to]. */
std::string renamed(const std::string& sql, const std::string& from, const std::string& to) {
    const std::regex word("(^|[^A-Za-z0-9_])" + std::regex_replace(from, std::regex("\\."), "\\.") + "(?![A-Za-z0-9_])", std::regex::icase);
    return std::regex_replace(sql, word, "$1" + to);
}

} // namespace

std::string TmsGb::build4server() const {
    if (!_query) return "";
    TFilterBuilder b = _query->builder;
    const auto config = baseServerConfig();
    if (config && config->supportsSpatial) {
        bool geo = false;
        for (std::size_t i = 0; i < _count; i++) geo = geo || modelClass(i)->hasGeo();
        if (geo) for (std::size_t i = 0; i < _count; i++) if (b.has(_query->names[i])) b.addSelect(TmsCore::columns(*modelClass(i), _query->names[i]));
    }
    else b.clearSelect();
    std::string cmd;
    for (char c : b.build4server()) cmd += c == '\\' ? std::string("\\\\") : std::string(1, c);     // MySQL lit « \ » comme un caractère spécial dans un texte, SQLite non
    for (std::size_t i = 0; i < _count; i++) {
        const Tclass& c = *modelClass(i);
        if (!c.getAttr("_state")) continue;                 // un modèle qui ne se synchronise pas
        const auto own = static_cast<const TBaseModel&>(c.prototype()).onSync();
        const std::optional<std::string> server = own ? own->getModelName() : std::nullopt;
        if (!server) continue;
        cmd = renamed(cmd, c.modelName(), *server);
        for (const Tattr* a : c.links()) cmd = renamed(cmd, *server + "." + a->name, *server + "." + a->name + "_id");
    }
    return cmd;
}

} // namespace ai::tambo::tmodeler
