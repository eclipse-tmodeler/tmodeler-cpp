/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/filter/TFilterBuilder.h"
#include <algorithm>
#include <cctype>

namespace ai::tambo::tmodeler {

namespace {

std::string joined(const std::vector<std::string>& all, const char* between) {
    std::string r;
    for (std::size_t i = 0; i < all.size(); i++) {
        if (i) r += between;
        r += all[i];
    }
    return r;
}

std::string named(const std::string& table, const std::string& name) { return name == table ? table : table + " " + name; }

} // namespace

// ---------------------------------------------------------------- ce qu'elle rend

TFilterBuilder& TFilterBuilder::select(const SelectClause& clause) {
    _select = clause.columns;
    _distinct = clause.distinct;
    return *this;
}

TFilterBuilder& TFilterBuilder::addSelect(const std::string& column) {
    _select.push_back(column);
    return *this;
}

TFilterBuilder& TFilterBuilder::addSelect(const SelectClause& clause) {
    _select.insert(_select.end(), clause.columns.begin(), clause.columns.end());
    _distinct = _distinct || clause.distinct;
    return *this;
}

TFilterBuilder& TFilterBuilder::clearSelect() {
    _select.clear();
    _extra.clear();
    _distinct = false;
    return *this;
}

TFilterBuilder& TFilterBuilder::backupSelect() {
    _saved = std::make_pair(_select, _distinct);
    return *this;
}

TFilterBuilder& TFilterBuilder::restoreSelect() {
    _select = _saved ? _saved->first : std::vector<std::string>();
    _distinct = _saved && _saved->second;
    return *this;
}

TFilterBuilder& TFilterBuilder::values(const std::vector<Tvalue>& all) {
    for (const Tvalue& v : all) addSelect(v.tx.column() + " AS " + v.name);
    return *this;
}

// ---------------------------------------------------------------- où elle les lit

TFilterBuilder& TFilterBuilder::from(const std::string& table, const std::string& name) {
    _table = table;
    _name = name;
    return *this;
}

TFilterBuilder& TFilterBuilder::joins(const std::vector<JoinClause>& all) {
    for (const JoinClause& j : all) {
        const std::size_t at = j.table.find_last_of(' ');
        const bool alias = at != std::string::npos;
        _joins.push_back({ j.type, alias ? j.table.substr(0, at) : j.table, alias ? j.table.substr(at + 1) : j.table, j.on, j.on });
    }
    return *this;
}

TFilterBuilder& TFilterBuilder::join(JoinType type, const std::string& table, const std::string& name, const std::string& on, const std::string& server) {
    _joins.push_back({ joinToString(type), table, name, on, server });
    return *this;
}

TFilterBuilder& TFilterBuilder::join(JoinType type, const std::string& table, const std::string& name, const std::vector<Tlink>& links, const Tpick* pick) {
    std::string on, server;
    for (const Tlink& l : links) {
        on += (on.empty() ? "(" : " OR ") + name + "." + l.column + " = " + (l.sign < 0 ? "-" : "") + l.key;
        if (l.sign > 0) server += (server.empty() ? "" : " OR ") + name + "." + l.column + " = " + l.key;
    }
    on += ")";
    if (pick) {
        std::vector<std::string> where{ on }, order;
        for (const Tx& tx : pick->where) where.push_back(tx.toScript());
        for (const Tx& tx : pick->order) order.push_back(tx.toScript());
        on = name + "._id IN (SELECT " + name + "._id FROM " + named(table, name) + " WHERE " + joined(where, " AND ")
            + " ORDER BY " + joined(order, ", ") + " LIMIT " + std::to_string(pick->limit) + " OFFSET " + std::to_string(pick->skip) + ")";
    }
    return join(type, table, name, on, server);
}

bool TFilterBuilder::has(const std::string& name) const {
    return name == _name || std::any_of(_joins.begin(), _joins.end(), [&](const Join& j) { return j.name == name; });
}

// ---------------------------------------------------------------- lesquelles

TFilterBuilder& TFilterBuilder::where(const Tx& tx) { return tx.empty() ? *this : where(tx.toScript()); }

TFilterBuilder& TFilterBuilder::where(const std::string& condition, const std::string& server) {
    if (!condition.empty()) _where.push_back({ condition, server });
    return *this;
}

TFilterBuilder& TFilterBuilder::where(const std::vector<WhereCondition>& conditions) {
    for (const WhereCondition& c : conditions) {
        if (c.op.empty()) { where(c.value); continue; }
        const bool number = !c.value.empty() && std::all_of(c.value.begin(), c.value.end(), [](unsigned char x) { return std::isdigit(x) != 0; });
        where(c.column + " " + c.op + " " + (number ? c.value : sqlLiteral(Tany(c.value))));
    }
    return *this;
}

TFilterBuilder& TFilterBuilder::having(const std::string& condition) {
    if (!condition.empty()) _having += (_having.empty() ? "" : " AND ") + condition;
    return *this;
}

// ---------------------------------------------------------------- dans quel ordre, et combien

TFilterBuilder& TFilterBuilder::sort(const std::vector<Tx>& all) {
    _orderBy.clear();
    _extra.clear();
    for (std::size_t i = 0; i < all.size(); i++) {
        const std::string text = all[i].toScript();
        if (all[i].script.empty()) { _orderBy.push_back(text); continue; }
        const auto [expression, direction] = splitOrder(text);
        const std::string alias = i == 0 ? "__distance" : "__distance" + std::to_string(i);
        _extra.push_back(expression + " AS " + alias);
        _orderBy.push_back(alias + " " + direction);
    }
    return *this;
}

/**
 * Sans tri demandé, les lignes viennent dans leur ordre d'arrivée. Il faut le dire à la base : quand elle passe par un index,
 * elle les rend sinon dans l'ordre de cet index.
 */
std::string TFilterBuilder::arrivalOrder() const {
    if (_name.empty() || _distinct || !_groupBy.empty() || !_having.empty()) return "";
    std::vector<std::string> names{ _name };
    for (const Join& j : _joins) if (std::find(names.begin(), names.end(), j.name) == names.end()) names.push_back(j.name);
    for (std::string& n : names) n += "._id";
    return joined(names, ", ");
}

std::string TFilterBuilder::build(const std::vector<std::string>* columns, bool server) const {
    std::string sql = _distinct ? "SELECT DISTINCT " : "SELECT ";
    sql += !_select.empty() ? joined(_select, ", ") : columns ? joined(*columns, ", ") : "*";
    for (const std::string& e : _extra) sql += ", " + e;
    if (!_table.empty()) sql += " FROM " + named(_table, _name);
    for (const Join& j : _joins) sql += " " + j.type + " JOIN " + named(j.table, j.name) + " ON " + (server ? j.server : j.on);
    for (std::size_t i = 0; i < _where.size(); i++) sql += (i ? " AND " : " WHERE ") + (server ? _where[i].server : _where[i].text);
    if (!_groupBy.empty()) sql += " GROUP BY " + joined(_groupBy, ", ");
    if (!_having.empty()) sql += " HAVING " + _having;
    const std::string order = !_orderBy.empty() ? joined(_orderBy, ", ") : columns ? arrivalOrder() : "";
    if (!order.empty()) sql += " ORDER BY " + order;
    if (_limit) {
        sql += " LIMIT " + std::to_string(*_limit);
        if (_offset > 0) sql += " OFFSET " + std::to_string(_offset);
    }
    return sql;
}

} // namespace ai::tambo::tmodeler
