/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/Ttable.h"

#include <algorithm>
#include <cctype>
#include <regex>

#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

namespace {

std::string joined(const std::vector<std::string>& all, const std::string& between) {
    std::string r;
    for (const std::string& s : all) r += (r.empty() ? "" : between) + s;
    return r;
}

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

const std::string ACTION = "ON DELETE\\s+(CASCADE|SET NULL|SET DEFAULT|RESTRICT|NO ACTION)";

} // namespace

// ---------------------------------------------------------------- une colonne

std::string TtableField::toScript() const {
    std::string r = _name + " " + _type;
    if (_maxlen > 0) r += "(" + std::to_string(_maxlen) + ")";
    if (!_constraints.empty()) r += " " + _constraints;
    if (!absent(_default)) r += " DEFAULT " + sqlLiteral(_default);
    return r;
}

std::string TtableField::toAddScript(const std::string& table) const {
    std::string r = "ALTER TABLE " + table + " ADD COLUMN " + _name + " " + _type;
    if (_maxlen > 0) r += "(" + std::to_string(_maxlen) + ")";
    if (!absent(_default)) {
        if (_constraints.find("NOT NULL") != std::string::npos) r += " NOT NULL";
        return r + " DEFAULT " + sqlLiteral(_default);
    }
    const std::string link = toForeignScript();
    return link.empty() ? r : r + link.substr(link.find(')') + 1);
}

std::string TtableField::toGeoScript(const std::string& table) const {
    const std::string dim = std::string(_geoDim == 2 ? "XY" : _geoDim == 3 ? "XYZ" : "") + (_geoMeasure ? "M" : "");
    return "SELECT AddGeometryColumn('" + table + "', '" + _name + "', " + std::to_string(_geoSrid) + ", '" + _geoType + "', '" + dim + "');\n";
}

std::string TtableField::toGeoSpatialIndexScript(const std::string& table) const {
    return "SELECT CreateSpatialIndex('" + table + "', '" + _name + "');\n";
}

std::string TtableField::toIndexScript(const std::string& table) const {
    return "CREATE INDEX IF NOT EXISTS idx_" + table + "_" + _name + " ON " + table + " (" + _name + ")";
}

std::string TtableField::toForeignScript() const {
    if (_targetTable.empty() || _targetField.empty()) return "";
    return "   FOREIGN KEY (" + _name + ") REFERENCES " + _targetTable + "(" + _targetField + ")" + (_onDelete.empty() ? "" : " ON DELETE " + _onDelete);
}

std::string TtableDriver::toScript() const {
    std::vector<std::string> lines;
    for (const TtableField& f : _fields) if (!f.isGeo()) lines.push_back("   " + f.toScript());
    if (_keys.size() > 1) lines.push_back("   PRIMARY KEY (" + joined(_keys, ", ") + ")");
    for (const TtableField& f : _fields) if (const std::string s = f.toForeignScript(); !s.empty()) lines.push_back(s);
    std::string r = "CREATE TABLE " + _name + " (\n" + joined(lines, ",\n") + "\n);\n";
    for (const TtableField& f : _fields) if (f.isGeo()) r += f.toGeoScript(_name);
    for (const TtableField& f : _fields) if (f.isSpatialIndex()) r += f.toGeoSpatialIndexScript(_name);
    return r;
}

// ---------------------------------------------------------------- les liens

std::string TtableLink::tableOf(const std::string& script) {
    static const std::regex name("CREATE TABLE (?:IF NOT EXISTS )?[\"`]?(\\w+)", std::regex::icase);
    std::smatch m;
    return std::regex_search(script, m, name) ? m[1].str() : "";
}

std::vector<TtableLink> TtableLink::read(const std::string& script) {
    static const std::regex foreign("FOREIGN KEY\\s*\\((\\w+)\\)\\s*REFERENCES\\s+(\\w+)\\s*\\(\\w*\\)\\s+" + ACTION, std::regex::icase);
    static const std::regex added("(\\w+) INTEGER REFERENCES\\s+(\\w+)\\s*\\(\\w*\\)\\s+" + ACTION, std::regex::icase);          // colonne ajoutée après coup
    static const std::regex state("\\b_state\\b");
    const std::string table = tableOf(script);
    const bool hasState = std::regex_search(script, state);
    std::vector<TtableLink> r;
    for (const std::regex* e : { &foreign, &added })
        for (std::sregex_iterator m(script.begin(), script.end(), *e), end; m != end; ++m)
            r.push_back({ table, (*m)[1].str(), (*m)[2].str(), upper((*m)[3].str()), hasState });
    return r;
}

// ---------------------------------------------------------------- une table

Ttable::Ttable(TtableDriver driver) : _driver(std::move(driver)), _watchers(std::make_shared<Watchers>()) {
    for (const TtableField& f : _driver.columns()) if (!f.isGeo() && !absent(f.defaultValue())) absents[f.name()] = f.defaultValue();
}

void Ttable::adopt(const Ttable* old) {
    if (!old || old == this) return;
    if (_watchers != old->_watchers) {
        const std::vector<std::shared_ptr<TModelObserver>> mine = observers();
        _watchers = old->_watchers;
        std::lock_guard<std::mutex> g(_watchers->lock);
        for (const auto& o : mine) if (std::find(_watchers->all.begin(), _watchers->all.end(), o) == _watchers->all.end()) _watchers->all.push_back(o);
    }
    std::vector<std::vector<std::string>> all = old->groups;
    for (const auto& g : groups) if (std::find(all.begin(), all.end(), g) == all.end()) all.push_back(g);
    groups = std::move(all);
}

std::shared_ptr<Ttable> Ttable::copy() const {
    auto r = std::make_shared<Ttable>(_driver);
    r->content = content;
    r->model = model;
    r->adopt(this);
    return r;
}

std::vector<TtableLink> Ttable::links() const {
    const auto& all = _driver.columns();
    const bool state = std::any_of(all.begin(), all.end(), [](const TtableField& f) { return f.name() == "_state"; });
    std::vector<TtableLink> r;
    for (const TtableField& f : all)
        if (!f.onDelete().empty() && !f.targetTable().empty() && !BaseField::isCore(f.name())) r.push_back({ name(), f.name(), f.targetTable(), f.onDelete(), state });
    return r;
}

std::string Ttable::groupScript(const std::vector<std::string>& columns) const {
    return "CREATE INDEX IF NOT EXISTS idx_" + name() + "_" + joined(columns, "_") + " ON " + name() + " (" + joined(columns, ", ") + ")";
}

// ---------------------------------------------------------------- les abonnés

std::vector<std::shared_ptr<TModelObserver>> Ttable::observers() const {
    std::lock_guard<std::mutex> g(_watchers->lock);
    return _watchers->all;
}

void Ttable::addObserver(const std::shared_ptr<TModelObserver>& observer) {
    if (!observer) return;
    std::lock_guard<std::mutex> g(_watchers->lock);
    if (std::find(_watchers->all.begin(), _watchers->all.end(), observer) == _watchers->all.end()) _watchers->all.push_back(observer);
}

void Ttable::removeObserver(const std::shared_ptr<TModelObserver>& observer) {
    std::lock_guard<std::mutex> g(_watchers->lock);
    auto& all = _watchers->all;
    const auto it = std::find(all.begin(), all.end(), observer);
    if (it != all.end()) all.erase(it);
}

void Ttable::notifyChange(const KeysType& changed, bool onCreate, bool onUpdate, bool onDelete) {
    KeysType keys = changed;
    const auto all = observers();
    if (onCreate) for (const auto& o : all) { o->onCreate(keys); o->onSave(keys); o->onModelChange(keys); }
    if (onUpdate) for (const auto& o : all) { o->onUpdate(keys); o->onSave(keys); o->onModelChange(keys); }
    if (onDelete) for (const auto& o : all) { o->onDelete(keys); o->onModelChange(keys); }
}

void Ttable::notifyEmit(TBaseModel& item) { for (const auto& o : observers()) o->onEmit(item); }

void Ttable::notifyServer(const KeysType& changed, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config,
    bool onServeCreate, bool onServeUpdate, bool onServeDelete, bool onServeRefresh) {
    KeysType ids = changed;
    const auto all = observers();
    if (onServeCreate) for (const auto& o : all) o->onServeCreate(ids, res, config);
    if (onServeUpdate) for (const auto& o : all) o->onServeUpdate(ids, res, config);
    if (onServeDelete) for (const auto& o : all) o->onServeDelete(ids, res, config);
    if (onServeRefresh) for (const auto& o : all) o->onServeRefresh(ids, res, config);
}

} // namespace ai::tambo::tmodeler
