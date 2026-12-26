/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/TdbDriver.h"

#include <algorithm>

namespace ai::tambo::tmodeler {

namespace {

std::string quoted(const std::string& s) { return sqlLiteral(Tany(s)); }

} // namespace

std::string TdbDriver::executeQuery(const std::string& sql) {
    std::string r;
    executeQuery(sql, {}, [&](const Trow& row) {
        for (int i = 0; i < row.size(); i++) {
            const Tany v = row.cell(i);
            r += row.name(i) + "=" + (absent(v) ? "null" : cellText(v)) + " ";
        }
        r += "\n";
    });
    return r;
}

bool TdbDriver::executeInserts(const std::string& table, const Tbatch& batch, KeysType* keys) {
    std::string names, places;
    for (const Tbatch::Column& c : batch.columns) {
        names += (names.empty() ? "" : ",") + c.name;
        places += (places.empty() ? "" : ",") + c.put;
    }
    const std::string sql = "INSERT INTO " + table + " (" + names + ") VALUES (" + places + ")";
    for (const std::vector<Tany>& row : batch.rows) {
        if (!executeSQL(sql, row)) return false;
        if (keys) keys->push_back(lastInsertRowId());
    }
    return true;
}

bool TdbDriver::executeUpdate(const std::string& table, const std::vector<Tbatch::Column>& columns, std::vector<Tany> values, const std::string& key, const Tany& value) {
    if (columns.empty()) return true;
    std::string set;
    for (const Tbatch::Column& c : columns) set += (set.empty() ? "" : ",") + c.name + " = " + c.put;
    values.push_back(value);
    return executeSQL("UPDATE " + table + " SET " + set + " WHERE " + key + " = ?", values);
}

bool TdbDriver::tableExists(const std::string& tableName) {
    bool r = false;
    executeQuery("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = " + quoted(tableName), {}, [&](const Trow&) { r = true; });
    return r;
}

bool TdbDriver::tableNotEmpty(const std::string& tableName) {
    bool r = false;
    executeQuery("SELECT 1 FROM " + tableName + " LIMIT 1", {}, [&](const Trow&) { r = true; });
    return r;
}

int TdbDriver::tableSize(const std::string& tableName) {
    int r = 0;
    executeQuery("SELECT COUNT(*) FROM " + tableName, {}, [&](const Trow& row) {
        const Tany n = row.cell(0);
        if (auto v = std::get_if<std::int64_t>(&n)) r = static_cast<int>(*v);
    });
    return r;
}

std::string TdbDriver::tableSchema(const std::string& tableName) {
    std::string r;
    executeQuery("PRAGMA table_info(" + tableName + ")", {}, [&](const Trow& row) { r += cellText(row.cell(1)) + " " + cellText(row.cell(2)) + "\n"; });
    return r;
}

std::vector<std::string> TdbDriver::linkedScripts() {
    std::vector<std::string> r;
    executeQuery("SELECT sql FROM sqlite_master WHERE type = 'table' AND sql LIKE '%ON DELETE%'", {}, [&](const Trow& row) {
        std::string s = cellText(row.cell(0));
        std::replace_if(s.begin(), s.end(), [](char c) { return c == '\r' || c == '\n'; }, ' ');
        r.push_back(std::move(s));
    });
    return r;
}

} // namespace ai::tambo::tmodeler
