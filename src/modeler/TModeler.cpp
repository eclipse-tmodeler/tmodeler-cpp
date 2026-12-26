/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "modeler/TModeler.h"
#include <algorithm>
#include <stdexcept>
#include "core/Log.h"
#include "core/Tclass.h"
#include "extension/intelligence/TAiEngine.h"
#include "extension/security/TSecurityEngine.h"
#include "extension/synchronization/TSyncEngine.h"
#include "field/utils/TDeepLink.h"
#include "model/TModelRegistry.h"
#include "ms/TmsGb.h"
#include "ms/data/TmsCore.h"
#include "notifs/Tnc.h"

namespace ai::tambo::tmodeler {

TModeler::TModeler()
    : _sync(std::make_shared<TSyncEngine>()), _security(std::make_shared<TSecurityEngine>()), _ai(std::make_shared<TAiEngine>()) {}

TModeler& TModeler::getInstance() {
    static TModeler* one = new TModeler();
    return *one;
}

TM::Builder TModeler::initialize(TM::DbType type, const std::string& dbDir, const std::string& dbName) {
    return TM::Builder().type(type).dbDir(dbDir).dbName(dbName);
}

// ---------------------------------------------------------------- ses bases

std::shared_ptr<Tdb> TModeler::named(const Bases& dbs, const std::string& name) {
    for (const auto& [id, db] : dbs) if (id == name) return db;
    return nullptr;
}

std::shared_ptr<Tdb> TModeler::home(const Tclass& cls, const Bases& dbs, const std::map<std::string, std::string>& pkgs) {
    if (auto db = named(dbs, cls.getDb())) return db;
    const auto pkg = pkgs.find(cls.getPackage());
    if (pkg != pkgs.end()) if (auto db = named(dbs, pkg->second)) return db;
    return dbs.empty() ? nullptr : dbs.front().second;
}

std::shared_ptr<Tdb> TModeler::home(const Tclass& cls) const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    if (auto db = home(cls, _dbs, _pkgs)) return db;
    throw std::runtime_error("No such db!!");
}

TModeler& TModeler::connect(std::shared_ptr<Tdb> db) {
    if (!db) throw std::invalid_argument("TModeler : base absente");
    Callback ready;
    {
        std::lock_guard<std::mutex> one(_starting);
        if (!db->open()) return *this;
        Bases dbs;
        std::map<std::string, std::string> pkgs;
        {
            std::shared_lock<std::shared_mutex> g(_mutex);
            dbs = _dbs;
            pkgs = _pkgs;
        }
        const Bases before = dbs;
        const auto same = std::find_if(dbs.begin(), dbs.end(), [&](const auto& e) { return e.first == db->dbName; });
        if (same == dbs.end()) dbs.emplace_back(db->dbName, db);
        else same->second = db;
        for (const std::string& pkg : db->packages) pkgs[pkg] = db->dbName;
        // Des modèles déjà utilisés ailleurs vont maintenant ici : leurs tables et leurs abonnés y arrivent avant que la base serve.
        for (const auto& [id, other] : before) {
            if (other == db) continue;
            for (const auto& table : other->tables()) if (table->model && home(*table->model, dbs, pkgs) == db) db->take(*table);
        }
        std::unique_lock<std::shared_mutex> g(_mutex);
        _dbs = std::move(dbs);
        _pkgs = std::move(pkgs);
        ready = _callback;
    }
    if (ready) ready();
    Tnc::getInstance().resumeIfReady();
    return *this;
}

TModeler& TModeler::connect(TApp& app) {
    for (const auto& db : app.dbs()) {
        {
            std::unique_lock<std::shared_mutex> g(_mutex);
            _apps[db->dbName] = &app;
        }
        connect(db);
    }
    return *this;
}

TModeler& TModeler::dbReady(Callback cb) {
    std::unique_lock<std::shared_mutex> g(_mutex);
    _callback = std::move(cb);
    return *this;
}

Tdb& TModeler::geTdb(const std::string& id, bool) const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    const auto db = id.empty() ? (_dbs.empty() ? nullptr : _dbs.front().second) : named(_dbs, id);
    if (!db) throw std::runtime_error("Tdb not found: " + id);
    return *db;
}

std::shared_ptr<Tdb> TModeler::getDbByPkg(const std::string& pkg) const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    const auto it = _pkgs.find(pkg);
    return it == _pkgs.end() ? nullptr : named(_dbs, it->second);
}

bool TModeler::hasDb() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    return !_dbs.empty();
}

std::vector<std::shared_ptr<Tdb>> TModeler::allDbs() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    std::vector<std::shared_ptr<Tdb>> all;
    for (const auto& [id, db] : _dbs) all.push_back(db);
    return all;
}

bool TModeler::holds(const Tdb& db, const std::string& table) const {
    const std::string pkg = table.substr(0, table.rfind('_'));
    std::shared_lock<std::shared_mutex> g(_mutex);
    for (const auto& [name, owner] : _pkgs) {
        std::string written = name;
        std::replace(written.begin(), written.end(), '.', '_');
        if (written == pkg) return owner == db.dbName;
    }
    return true;
}

std::string TModeler::defaultDbName() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    return _dbs.empty() ? "" : _dbs.front().first;
}

TApp* TModeler::appOf(const std::string& dbName) const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    const auto it = _apps.find(dbName);
    return it == _apps.end() ? nullptr : it->second;
}

// ---------------------------------------------------------------- ses modèles

TmsGb* TModeler::findTms(const std::string& name) const {
    const Tclass* c = TModelRegistry::classOf(name);
    return c ? c->manager() : nullptr;
}

int TModeler::deepLinkDepth() const { return TDeepLink::defaultDepth(); }

TModeler& TModeler::deepLinkDepth(int v) {
    TDeepLink::defaultDepth(std::max(0, v));
    return *this;
}

// ---------------------------------------------------------------- ses moteurs

namespace {

/** Met [next] à la place de [mine], qui reste en vie : un autre fil peut être en train de s'en servir. */
template <class E>
void replace(std::shared_mutex& lock, std::shared_ptr<E>& mine, std::shared_ptr<E> next, std::vector<std::shared_ptr<void>>& former) {
    if (!next) next = std::make_shared<E>();
    std::unique_lock<std::shared_mutex> g(lock);
    former.push_back(mine);
    mine = std::move(next);
}

} // namespace

TSyncEngine& TModeler::syncEngine() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    return *_sync;
}

TSecurityEngine& TModeler::securityEngine() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    return *_security;
}

TAiEngine& TModeler::aiEngine() const {
    std::shared_lock<std::shared_mutex> g(_mutex);
    return *_ai;
}

TModeler& TModeler::synchronization(std::shared_ptr<TSyncEngine> engine) {
    replace(_mutex, _sync, std::move(engine), _former);
    Tnc::getInstance().resumeIfReady();
    return *this;
}

TModeler& TModeler::notifications(const std::function<void(TncConfig&)>& block) {
    Tnc::config(block);
    return *this;
}

TModeler& TModeler::security(std::shared_ptr<TSecurityEngine> engine) {
    replace(_mutex, _security, std::move(engine), _former);
    return *this;
}

TModeler& TModeler::intelligence(std::shared_ptr<TAiEngine> engine) {
    replace(_mutex, _ai, std::move(engine), _former);
    return *this;
}

// ---------------------------------------------------------------- ses dossiers et son serveur

TModeler& TModeler::with(std::shared_ptr<TModelerListener> listener) {
    _listener = std::move(listener);
    if (!_listener) return *this;
    for (const auto& db : _listener->onLoadBases({})) connect(db);
    _listener->onPrepareSync();
    return *this;
}

std::string TModeler::host() const { return _listener ? _listener->onLoadServerHost() : _serverHost; }
std::string TModeler::mediaHost() const { return _listener ? _listener->onLoadMediaHost() : ""; }
std::string TModeler::mediaFullHost() const { return host() + "/" + mediaHost(); }
std::string TModeler::baseDir() const { return _listener ? _listener->onLoadMediaDir("") : _mediaDir; }
std::string TModeler::tmpDir() const { return _listener ? _listener->onLoadMediaTmpDir() : "tmp"; }

std::string TModeler::serverHost() const {
    return _listener ? host() + "/" + _listener->onLoadBaseUrl() + "/" + _listener->onLoadVersion() : host();
}

} // namespace ai::tambo::tmodeler
