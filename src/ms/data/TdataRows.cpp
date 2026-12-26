/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TdataRows.h"
#include <algorithm>
#include "db/Tdb.h"
#include "model/Tstate.h"

namespace ai::tambo::tmodeler {

int TdataRows::create(const TmsGb& tms, const TmsGb::Items& items) {
    if (items.empty()) return 0;
    const std::shared_ptr<Tdb> db = tms.db();
    const auto table = db->table(tms.name());
    if (!table) return 0;
    const AttrList& attrs = tms.modelClass()->getAttrs();
    Tbatch batch;
    std::vector<const Tany*> absents;
    for (const Tattr& a : attrs) {
        batch.columns.push_back({ a.name, a.model().toSql() });
        const auto it = table->absents.find(a.name);
        absents.push_back(it == table->absents.end() ? nullptr : &it->second);
    }
    batch.rows.reserve(items.size());
    for (const TBaseModel* item : items) {
        std::vector<Tany> row;
        row.reserve(attrs.size());
        for (std::size_t i = 0; i < attrs.size(); i++) {
            const Tany& v = attrs[i].of(*item).getValue();
            row.push_back(absent(v) && absents[i] ? *absents[i] : v);
        }
        batch.rows.push_back(std::move(row));
    }
    KeysType keys;
    if (!db->executeInserts(tms.name(), batch, &keys) || keys.size() != items.size()) return 0;
    for (std::size_t i = 0; i < items.size(); i++) items[i]->_id = keys[i];
    db->notifyChange(tms.name(), keys, true, false, false);
    return static_cast<int>(items.size());
}

int TdataRows::update(const TmsGb& tms, const TmsGb::Items& items) {
    if (items.empty()) return 0;
    const std::shared_ptr<Tdb> db = tms.db();
    const auto table = db->table(tms.name());
    if (!table) return 0;
    const AttrList& attrs = tms.modelClass()->getAttrs();
    KeysType keys;
    std::vector<Tbatch::Column> columns;
    std::vector<Tany> values;
    for (const TBaseModel* item : items) {
        columns.clear();
        values.clear();
        for (const Tattr& a : attrs) {
            // `linkers` n'est écrit que par TdataLinks : un objet en mémoire peut n'en avoir qu'une ancienne liste.
            if (a.name == "_id" || a.name == "linkers") continue;
            const BaseField& f = a.of(*item);
            Tany v = f.getValue();
            if (absent(v)) {
                if (!f.cleared()) continue;
                const auto it = table->absents.find(a.name);
                if (it != table->absents.end()) v = it->second;
            }
            columns.push_back({ a.name, f.toSql() });
            values.push_back(std::move(v));
        }
        keys.push_back(item->_id.get());
        if (!columns.empty() && !db->executeUpdate(tms.name(), columns, values, "_id", Tany(keys.back()))) return 0;
    }
    db->notifyChange(tms.name(), keys, false, true, false);
    return static_cast<int>(items.size());
}

std::string TdataRows::list(const KeysType& keys, std::size_t from) {
    std::string r;
    for (std::size_t i = from; i < std::min(keys.size(), from + PACK); i++) r += (i > from ? ", " : "") + std::to_string(keys[i]);
    return r;
}

bool TdataRows::erase(Tdb& db, const std::string& table, const KeysType& keys) {
    for (std::size_t i = 0; i < keys.size(); i += PACK)
        if (!db.executeSQL("DELETE FROM " + table + " WHERE _id IN (" + list(keys, i) + ")")) return false;
    return true;
}

void TdataRows::eraseStates(const std::vector<std::int64_t>& links) {
    KeysType keys;
    for (std::int64_t link : links) if (link < 0) keys.push_back(-link);
    if (keys.empty()) return;
    try { if (Tstate::tms.ready()) erase(*Tstate::tms.db(), Tstate::tms.name(), keys); }
    catch (const std::exception&) {}
}

} // namespace ai::tambo::tmodeler
