/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TdataCascade.h"
#include <algorithm>
#include <deque>
#include "core/Log.h"
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "model/TModelGb.h"
#include "model/TModelRegistry.h"
#include "modeler/TModeler.h"
#include "ms/data/TdataRows.h"

namespace ai::tambo::tmodeler {

namespace {

std::int64_t number(const Tany& v) {
    const auto* n = std::get_if<std::int64_t>(&v);
    return n ? *n : 0;
}

} // namespace

std::unique_ptr<TdataCascade> TdataCascade::follow(const TmsGb& tms, const TmsGb::Items& items, bool fromServer) {
    const std::string& table = tms.name();
    TModeler& app = TModeler::getInstance();
    std::vector<Base> bases;
    bool cites = false;
    for (const std::shared_ptr<Tdb>& db : app.allDbs()) {
        std::vector<TtableLink> links;
        for (TtableLink& link : db->links()) {
            if (link.action == TtableLink::NO_ACTION) continue;
            cites = cites || link.target == table;
            if (app.holds(*db, link.table)) links.push_back(std::move(link));
        }
        bases.emplace_back(db, std::move(links));
    }
    if (!cites) return nullptr;
    auto all = std::make_unique<TdataCascade>();
    all->_bases = std::move(bases);
    all->_fromServer = fromServer;
    Part root{ tms.db(), table, std::nullopt, {} };
    const bool state = tms.modelClass()->getAttr("_state") != nullptr;
    for (const TBaseModel* item : items)
        if (item->isSaved()) root.rows.push_back({ item->_id.get(), item->id.get(), state ? static_cast<const TModelGb*>(item)->_state.dep() : 0 });
    all->follow(std::move(root));
    return all;
}

void TdataCascade::follow(Part root) {
    std::deque<Part> waiting;
    waiting.push_back(std::move(root));
    while (!waiting.empty()) {
        Part part = std::move(waiting.front());
        waiting.pop_front();
        std::set<std::int64_t>& known = _seen[{ part.db.get(), part.table }];
        std::vector<Row> fresh;
        for (const Row& row : part.rows) if (known.insert(row.key).second) fresh.push_back(row);        // un objet cité en rond n'est suivi qu'une fois
        if (fresh.empty()) continue;
        part.rows = std::move(fresh);
        KeysType cited;
        for (const Row& row : part.rows) {
            if (row.id > 0) cited.push_back(row.id);
            cited.push_back(-row.key);
        }
        for (const Base& base : _bases) for (const TtableLink& link : base.second) {
            if (link.target != part.table) continue;
            Part next{ base.first, link.table, link, {} };
            std::vector<Row> citing = TdataCascade::citing(next, cited);
            if (citing.empty()) continue;
            if (link.action == TtableLink::CASCADE) {
                const bool marks = !_fromServer && TModelRegistry::coreOf(link.table);
                const auto own = std::stable_partition(citing.begin(), citing.end(), [&](const Row& r) { return marks && r.id != 0 && r.state != 0; });
                if (own != citing.begin()) _marked.push_back({ base.first, link.table, link, std::vector<Row>(citing.begin(), own) });
                next.rows.assign(own, citing.end());
                waiting.push_back(std::move(next));
                continue;
            }
            next.rows = std::move(citing);
            (link.action == TtableLink::RESTRICT ? _blocking : _emptied).push_back(std::move(next));
        }
        _gone.push_back(std::move(part));
    }
}

/** Les lignes dont le lien cite l'une de ces valeurs. */
std::vector<TdataCascade::Row> TdataCascade::citing(const Part& part, const KeysType& cited) {
    const TtableLink& link = *part.link;
    std::vector<Row> all;
    for (std::size_t i = 0; i < cited.size(); i += TdataRows::PACK)
        part.db->executeQuery("SELECT _id, id" + std::string(link.state ? ", _state" : "") + " FROM " + link.table + " WHERE " + link.column + " IN (" + TdataRows::list(cited, i) + ")", {}, [&](const Trow& row) {
            all.push_back({ number(row.cell(0)), number(row.cell(1)), link.state ? number(row.cell(2)) : 0 });
        });
    return all;
}

/** Ce qui reste d'une liste une fois retirées les lignes supprimées dans le même geste. */
KeysType TdataCascade::staying(const Part& part) const {
    const auto going = _seen.find({ part.db.get(), part.table });
    KeysType keys;
    for (const Row& row : part.rows) if (going == _seen.end() || going->second.count(row.key) == 0) keys.push_back(row.key);
    return keys;
}

std::string TdataCascade::name(const std::string& table) {
    if (const Tclass* c = TModelRegistry::classOf(table)) return c->name();
    const std::size_t at = table.rfind('_');
    return at == std::string::npos ? table : table.substr(at + 1);
}

void TdataCascade::allowed(const std::string& model) const {
    std::vector<std::string> reasons;
    for (const Part& part : _blocking) {
        const std::size_t n = staying(part).size();
        if (n == 0) continue;
        const std::string why = model + " : suppression refusée, encore cité par " + name(part.table) + "." + part.link->column + " (" + std::to_string(n) + " ligne" + (n > 1 ? "s" : "") + ")";
        if (std::find(reasons.begin(), reasons.end(), why) == reasons.end()) reasons.push_back(why);
    }
    if (reasons.empty()) return;
    if (!_fromServer) throw TdbRefused(reasons);
    Log::tm("supprimé par le serveur : " + std::string(TdbRefused(reasons).what()));
}

void TdataCascade::execute() {
    const auto refused = [](const Part& part, const std::string& what) { return TdbRefused(name(part.table) + " : " + what + " (" + part.db->lastError() + ")"); };
    for (const Part& part : _emptied) {
        const KeysType keys = staying(part);
        if (keys.empty()) continue;
        const std::string& column = part.link->column;
        Tany value;
        if (part.link->action == TtableLink::SET_DEFAULT) if (const auto table = part.db->table(part.table)) {
            const auto it = table->absents.find(column);
            if (it != table->absents.end()) value = it->second;
        }
        for (std::size_t i = 0; i < keys.size(); i += TdataRows::PACK)
            if (!part.db->executeSQL("UPDATE " + part.table + " SET " + column + " = ? WHERE _id IN (" + TdataRows::list(keys, i) + ")", { value })) throw refused(part, "lien " + column + " impossible à vider");
        part.db->notifyChange(part.table, keys, false, true, false);
    }
    const auto keysOf = [](const Part& part) {
        KeysType keys;
        for (const Row& row : part.rows) keys.push_back(row.key);
        return keys;
    };
    for (const Part& part : _marked) {
        const TmsCore* core = TModelRegistry::coreOf(part.table);
        const TmsGb* tms = core ? core->klass().manager() : nullptr;
        if (!tms) continue;
        const std::vector<std::shared_ptr<TBaseModel>> all = tms->manyByKeys(keysOf(part));
        TmsGb::Items items;
        for (const auto& item : all) items.push_back(item.get());
        tms->remove(false, items);
    }
    std::vector<std::int64_t> states;
    for (auto part = _gone.rbegin(); part != _gone.rend(); ++part) {
        if (!part->link) continue;
        const KeysType keys = keysOf(*part);
        if (!TdataRows::erase(*part->db, part->table, keys)) throw refused(*part, "suppression");
        part->db->notifyChange(part->table, keys, false, false, true);
        for (const Row& row : part->rows) states.push_back(row.state);
    }
    TdataRows::eraseStates(states);
}

} // namespace ai::tambo::tmodeler
