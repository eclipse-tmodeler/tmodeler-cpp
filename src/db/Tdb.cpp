/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/Tdb.h"

#include <algorithm>
#include <filesystem>
#include <regex>
#include <stdexcept>

#include "core/Log.h"
#include "core/Tclass.h"
#include "db/TdbAtomic.h"
#include "db/TspatialiteDriver.h"
#include "db/TsqliteDriver.h"
#include "extension/synchronization/core/TServerConfigBase.h"
#include "field/base/BaseField.h"
#include "field/operation/Tx.h"
#include "model/TModelRegistry.h"

namespace ai::tambo::tmodeler {

namespace {

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}

/** Ce texte fait disparaître ou change une table. */
bool changesSchema(const std::string& sql) {
    const std::size_t at = sql.find_first_not_of(" \t\r\n");
    if (at == std::string::npos) return false;
    const std::string start = lower(sql.substr(at, 5));
    return start.compare(0, 4, "drop") == 0 || start == "alter";
}

} // namespace

Tdb::Tdb(std::unique_ptr<TdbDriver> driver) : serverConfig(std::make_shared<TServerConfigBase>()), _driver(std::move(driver)) {
    if (!_driver) throw std::invalid_argument("TModeler : une base a besoin d'un moteur");
}

Tdb::~Tdb() = default;

/** Le fichier de cette base dans [dir], créé au besoin ; un nom qui dit déjà où il est, et `:memory:`, restent tels quels. */
static std::string placed(const std::string& dir, const std::string& name) {
    if (dir.empty() || name.empty() || name.front() == ':' || std::filesystem::u8path(name).is_absolute()) return name;
    std::error_code e;
    std::filesystem::create_directories(std::filesystem::u8path(dir), e);
    return dir.find_last_of("/\\") == dir.size() - 1 ? dir + name : dir + "/" + name;
}

bool Tdb::open() {
    {
        std::lock_guard<std::mutex> g(_lock);
        _checked.clear();
        _late.clear();
        for (const auto& [name, t] : _tables) _late.push_back(t);          // rouverte : ses tables sont contrôlées avant le prochain usage
        _isLate = !_late.empty();
        _links = nullptr;
    }
    return _driver->open(placed(dbDir, dbName));
}

void Tdb::close() { _driver->close(); }

// ---------------------------------------------------------------- les tables

std::shared_ptr<Ttable> Tdb::table(const std::string& name) const {
    std::lock_guard<std::mutex> g(_lock);
    const auto it = _tables.find(name);
    return it == _tables.end() ? nullptr : it->second;
}

std::vector<std::shared_ptr<Ttable>> Tdb::tables() const {
    std::lock_guard<std::mutex> g(_lock);
    std::vector<std::shared_ptr<Ttable>> r;
    for (const auto& [name, t] : _tables) r.push_back(t);
    return r;
}

std::shared_ptr<Ttable> Tdb::known(const std::string& name) const {
    std::lock_guard<std::mutex> g(_lock);
    if (!_checked.count(name)) return nullptr;
    const auto it = _tables.find(name);
    return it == _tables.end() ? nullptr : it->second;
}

bool Tdb::tableExists(const std::string& name) {
    ready();
    return _driver->tableExists(name);
}

void Tdb::take(const Ttable& from) {
    std::lock_guard<std::mutex> g(_lock);
    auto& mine = _tables[from.name()];
    if (mine) mine->adopt(&from);
    else {
        mine = from.copy();
        _late.push_back(mine);
        _isLate = true;
    }
    _links = nullptr;
}

bool Tdb::createTable(std::shared_ptr<Ttable> table) {
    if (const std::optional<bool> done = TdbAtomic::writeNow(*this, [&] { return install(std::vector<std::shared_ptr<Ttable>>{ table }); })) return *done;
    std::lock_guard<std::mutex> g(_lock);
    auto& mine = _tables[table->name()];
    if (!mine) mine = table;
    else if (!mine->content) mine->content = table->content;
    _late.push_back(mine);
    _isLate = true;
    _links = nullptr;
    return true;
}

/** Une seule écriture sur le disque pour toutes ces tables, leurs index et leurs colonnes de formes : la première ouverture est rapide. */
bool Tdb::install(const std::vector<std::shared_ptr<Ttable>>& tables) {
    const bool alone = !TdbAtomic::isOpen() && _driver->begin();
    bool done = true;
    for (const auto& t : tables) done = install(t) && done;
    if (!alone || _driver->commit()) return done;
    Log::tm("tables de la base " + dbName + " impossibles à écrire : " + _driver->lastError());
    _driver->rollback();
    std::lock_guard<std::mutex> g(_lock);
    for (const auto& t : tables) _checked.erase(t->name());
    return false;
}

bool Tdb::install(const std::shared_ptr<Ttable>& table) {
    if (const auto same = known(table->name())) {           // un autre fil a pu la contrôler pendant qu'on attendait
        if (!same->content) same->content = table->content;
        return true;
    }
    if (!build(*table)) return false;
    std::lock_guard<std::mutex> g(_lock);
    auto& mine = _tables[table->name()];
    table->adopt(mine.get());
    mine = table;
    _checked.insert(table->name());
    _links = nullptr;
    if (TdbAtomic::isOpen()) _recent.push_back(table);
    return true;
}

void Tdb::ready() {
    if (!_isLate) return;
    TdbAtomic::write(*this, [&] {
        std::vector<std::shared_ptr<Ttable>> waiting;
        {
            std::lock_guard<std::mutex> g(_lock);
            waiting.swap(_late);
            _isLate = false;
        }
        install(waiting);
    });
}

bool Tdb::build(const Ttable& table) {
    const std::string& name = table.name();
    if (!_driver->isSpatial())
        for (const TtableField& f : table.driver().columns())
            if (f.isGeo()) Log::tm("table " + name + " : cette base ne sait pas ranger une forme (" + f.name() + ") ; il lui faut `type(Tdb::Type::SPATIALITE)`");
    if (_driver->tableExists(name)) upgrade(const_cast<Ttable&>(table));
    else if (!_driver->createTable(table.driver().toScript()) || !_driver->tableExists(name)) {
        Log::tm("table " + name + " impossible à créer : " + _driver->lastError());
        return false;
    }
    for (const TtableField& f : table.driver().columns()) if (f.isIndexed()) _driver->executeSQL(f.toIndexScript(name));
    std::vector<std::vector<std::string>> groups = table.groups;
    if (const auto before = this->table(name)) for (const auto& g : before->groups) if (std::find(groups.begin(), groups.end(), g) == groups.end()) groups.push_back(g);
    for (const auto& g : groups) _driver->executeSQL(table.groupScript(g));
    return true;
}

/**
 * Une table déjà là peut venir d'une version précédente de l'application :
 * - un champ ajouté depuis au modèle : sa colonne est ajoutée, les lignes restent ;
 * - une valeur par défaut que le modèle n'a plus : la valeur absente est alors écrite NULL.
 */
void Tdb::upgrade(Ttable& table) {
    const std::string& name = table.name();
    std::map<std::string, bool> known;                      // la colonne, et si elle a une valeur par défaut
    _driver->executeQuery("PRAGMA table_info(" + name + ")", {}, [&](const Trow& row) { known[lower(cellText(row.cell(1)))] = !absent(row.cell(4)); });
    std::vector<const TtableField*> unique;
    for (const TtableField& f : table.driver().columns()) {
        const auto it = known.find(lower(f.name()));
        if (f.isGeo()) {
            if (it == known.end() && _driver->isSpatial()) _driver->executeSQL(f.toGeoScript(name));
        }
        else if (it == known.end()) _driver->executeSQL(f.toAddScript(name));
        else if (it->second && absent(f.defaultValue()) && f.name() != "_id") table.absents[f.name()] = Tany();
        if (f.constraints().find("UNIQUE") != std::string::npos && f.name() != "_id" && f.name() != "id") unique.push_back(&f);
    }
    // Un champ devenu unique après coup : la table ne le sait pas (TModeler le vérifie), il lui faut un index pour chercher vite.
    if (unique.empty()) return;
    std::string script;
    _driver->executeQuery("SELECT sql FROM sqlite_master WHERE type = 'table' AND name = '" + name + "'", {}, [&](const Trow& row) { script = cellText(row.cell(0)); });
    for (const TtableField* f : unique)
        if (!std::regex_search(script, std::regex("\\b" + f->name() + "\\b[^,]*\\bUNIQUE\\b"))) _driver->executeSQL(f->toIndexScript(name));
}

void Tdb::index(const std::string& name, const std::vector<std::string>& columns) {
    const auto t = table(name);
    if (!t || std::find(t->groups.begin(), t->groups.end(), columns) != t->groups.end()) return;
    TdbAtomic::write(*this, [&] {
        t->groups.push_back(columns);
        _driver->executeSQL(t->groupScript(columns));
        std::lock_guard<std::mutex> g(_lock);
        if (TdbAtomic::isOpen()) _recent.push_back(t);
    });
}

std::vector<TtableLink> Tdb::links() {
    ready();
    {
        std::lock_guard<std::mutex> g(_lock);
        if (_links) return *_links;
    }
    std::vector<TtableLink> r;
    for (const auto& t : tables()) for (TtableLink& l : t->links()) r.push_back(std::move(l));
    // Une table dont le modèle n'a pas encore servi depuis le démarrage : ses liens sont lus dans la base elle-même.
    // Un modèle que l'application n'a plus ne peut rien interdire : personne ne pourrait supprimer les lignes qui bloquent.
    for (const std::string& script : _driver->linkedScripts()) {
        if (table(TtableLink::tableOf(script))) continue;
        for (TtableLink& l : TtableLink::read(script))
            if (!BaseField::isCore(l.column) && (l.action != TtableLink::RESTRICT || TModelRegistry::classOf(l.table))) r.push_back(std::move(l));
    }
    std::lock_guard<std::mutex> g(_lock);
    _links = std::make_shared<const std::vector<TtableLink>>(r);
    return r;
}

bool Tdb::dropTable(const std::string& name, const KeysType& keys) {
    ready();
    const bool done = TdbAtomic::write(*this, [&] {
        {
            std::lock_guard<std::mutex> g(_lock);
            _checked.erase(name);
            _links = nullptr;
        }
        return _driver->dropTable(name);
    });
    if (done) notifyChange(name, keys, false, false, true);
    return done;
}

bool Tdb::tableNotEmpty(const std::string& name) {
    ready();
    return _driver->tableNotEmpty(name);
}

int Tdb::tableSize(const std::string& name) {
    ready();
    return _driver->tableSize(name);
}

bool Tdb::commit() {
    if (!_driver->commit()) return false;
    std::lock_guard<std::mutex> g(_lock);
    _recent.clear();
    return true;
}

/** Rien n'est gardé, pas même une table ou une colonne ajoutée au passage : on les remet. */
void Tdb::rollback() {
    _driver->rollback();
    std::vector<std::shared_ptr<Ttable>> again;
    {
        std::lock_guard<std::mutex> g(_lock);
        again.swap(_recent);
    }
    for (const auto& t : again) build(*t);
}

// ---------------------------------------------------------------- lire et écrire

bool Tdb::executeSQL(const std::string& sql) { return executeSQL(sql, {}); }

bool Tdb::executeSQL(const std::string& sql, const std::vector<Tany>& values) {
    ready();
    return TdbAtomic::write(*this, [&] {
        if (changesSchema(sql)) {
            std::lock_guard<std::mutex> g(_lock);
            _checked.clear();
            _links = nullptr;
        }
        const bool done = _driver->executeSQL(sql, values);
        if (!done) Log::tm("refusé par la base (" + _driver->lastError() + ") : " + sql);
        return done;
    });
}

bool Tdb::executeInserts(const std::string& table, const Tbatch& batch, KeysType* keys) {
    ready();
    return TdbAtomic::write(*this, [&] { return _driver->executeInserts(table, batch, keys); });
}

bool Tdb::executeUpdate(const std::string& table, const std::vector<Tbatch::Column>& columns, const std::vector<Tany>& values, const std::string& key, const Tany& value) {
    ready();
    return TdbAtomic::write(*this, [&] { return _driver->executeUpdate(table, columns, values, key, value); });
}

bool Tdb::executeQuery(const std::string& sql, const std::vector<Tany>& values, const TdbDriver::Each& each) {
    ready();
    const bool done = _driver->executeQuery(sql, values, each);
    if (!done) Log::tm("lecture refusée par la base (" + _driver->lastError() + ") : " + sql);
    return done;
}

std::string Tdb::executeQuery(const std::string& sql) {
    ready();
    return _driver->executeQuery(sql);
}

std::vector<std::vector<Tany>> Tdb::rows(const std::string& table, const std::vector<std::string>& columns, const Tx& where) {
    std::string sql = "SELECT ";
    for (std::size_t i = 0; i < columns.size(); i++) sql += (i ? ", " : "") + table + "." + columns[i];
    sql += " FROM " + table;
    if (!where.empty()) sql += " WHERE " + where.on(table).toScript();
    std::vector<std::vector<Tany>> r;
    executeQuery(sql, {}, [&](const Trow& row) {
        r.emplace_back();
        for (int i = 0; i < row.size(); i++) r.back().push_back(row.cell(i));
    });
    return r;
}

// ---------------------------------------------------------------- les abonnés

void Tdb::addObserver(const std::string& modelName, const std::shared_ptr<TModelObserver>& observer) {
    if (const auto t = table(modelName)) t->addObserver(observer);
}

void Tdb::removeObserver(const std::string& modelName, const std::shared_ptr<TModelObserver>& observer) {
    if (const auto t = table(modelName)) t->removeObserver(observer);
}

void Tdb::notifyChange(const std::string& modelName, const KeysType& keys, bool onCreate, bool onUpdate, bool onDelete) {
    if (!table(modelName)) return;
    TdbAtomic::after([this, modelName, keys, onCreate, onUpdate, onDelete] {
        if (const auto t = table(modelName)) t->notifyChange(keys, onCreate, onUpdate, onDelete);
    });
}

void Tdb::notifyServer(const std::string& modelName, const KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config,
    bool onServeCreate, bool onServeUpdate, bool onServeDelete, bool onServeRefresh) {
    if (const auto t = table(modelName)) t->notifyServer(ids, res, config, onServeCreate, onServeUpdate, onServeDelete, onServeRefresh);
}

// ---------------------------------------------------------------- la construire

Tdb::Builder& Tdb::Builder::type(Type v) {
    if (v == Type::SPATIALITE) return driver(std::make_unique<TspatialiteDriver>());
    return driver(std::make_unique<TsqliteDriver>());
}

Tdb::Builder& Tdb::Builder::driver(std::unique_ptr<TdbDriver> v) {
    _db = std::make_unique<Tdb>(std::move(v));
    return *this;
}

} // namespace ai::tambo::tmodeler
