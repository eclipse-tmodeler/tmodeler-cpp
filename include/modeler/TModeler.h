/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <utility>
#include <vector>
#include "../db/Tdb.h"
#include "TApp.h"
#include "TM.h"
#include "TMProvider.h"
#include "TModelerListener.h"

namespace ai::tambo::tmodeler {

class TAiEngine;
class Tclass;
class TmsGb;
class TncConfig;
class TSecurityEngine;
class TSyncEngine;

/**
 * Le programme : ses bases, et les moteurs qu'on lui branche. Il n'y en a qu'un.
 *
 * `TModeler::start().connect(TsqliteDriver::db("boutique"));`
 */
class TModeler {
public:
    using Callback = std::function<void()>;

    static TModeler& getInstance();
    static TModeler& start() { return getInstance(); }
    static TM::Builder initialize(TM::DbType type, const std::string& dbDir, const std::string& dbName);

    TModeler(const TModeler&) = delete;
    TModeler& operator=(const TModeler&) = delete;

    TM::DbType _dbType = TM::DbType::SQLITE;
    std::string _dbDir, _dbName, _mediaDir, _serverHost;

    // ------------------------------------------------------------ ses bases

    /** Ouvre cette base et la branche ; les modèles qu'elle accepte y vont maintenant. Rien ne change si elle ne s'ouvre pas. */
    TModeler& connect(std::shared_ptr<Tdb> db);
    TModeler& connect(std::unique_ptr<Tdb> db) { return connect(std::shared_ptr<Tdb>(std::move(db))); }
    /** Branche toutes les bases de l'application et les rattache à elle (bande passante). */
    TModeler& connect(TApp& app);
    TModeler& init(std::shared_ptr<Tdb> db) { return connect(std::move(db)); }
    TModeler& init(std::unique_ptr<Tdb> db) { return connect(std::move(db)); }
    /** Appelé après chaque base branchée. */
    TModeler& dbReady(Callback cb);

    /** La base de ce nom, ou la première si le nom est vide ; lève `std::runtime_error` si elle n'est pas branchée. */
    Tdb& geTdb(const std::string& id, bool rw = false) const;
    Tdb& geTdb(const Tclass& cls) const { return *home(cls); }
    /** La base qui accepte ce package ; `nullptr` si aucune. */
    std::shared_ptr<Tdb> getDbByPkg(const std::string& pkg) const;
    /** Où un modèle est rangé : la base qu'il nomme, sinon celle qui accepte son package, sinon la première branchée. */
    std::shared_ptr<Tdb> home(const Tclass& cls) const;
    /** Faux tant qu'aucune base n'est branchée. */
    bool hasDb() const;
    std::vector<std::shared_ptr<Tdb>> allDbs() const;
    /** Faux si le modèle de cette table est rangé maintenant dans une autre base : celle-ci est restée ouverte, mais ne sert plus. */
    bool holds(const Tdb& db, const std::string& table) const;
    /** La première base branchée ; vide s'il n'y en a pas. */
    std::string defaultDbName() const;
    /** L'application de cette base ; `nullptr` si elle a été branchée seule. */
    TApp* appOf(const std::string& dbName) const;

    // ------------------------------------------------------------ ses modèles

    /** Le gestionnaire du modèle rangé dans cette table ; `nullptr` si l'application n'en a pas. */
    TmsGb* findTms(const std::string& name) const;
    /** Jusqu'où les liens sont suivis à la lecture, pour toute l'application. Infini par défaut ; à régler au démarrage. */
    int deepLinkDepth() const;
    TModeler& deepLinkDepth(int v);

    // ------------------------------------------------------------ ses moteurs, inactifs tant qu'on n'en branche pas

    TSyncEngine& syncEngine() const;
    TSecurityEngine& securityEngine() const;
    TAiEngine& aiEngine() const;

    TModeler& synchronization(std::shared_ptr<TSyncEngine> engine);
    TModeler& security(std::shared_ptr<TSecurityEngine> engine);
    TModeler& intelligence(std::shared_ptr<TAiEngine> engine);
    /** Règle les notifications instantanées (`Tnc`). */
    TModeler& notifications(const std::function<void(TncConfig&)>& block);

    // ------------------------------------------------------------ ses dossiers et son serveur (ancienne façon de les décrire)

    TModeler& with(std::shared_ptr<TModelerListener> listener);
    TModelerListener* listener() const { return _listener.get(); }
    std::string host() const;
    std::string serverHost() const;
    std::string mediaHost() const;
    std::string mediaFullHost() const;
    std::string baseDir() const;
    std::string mediaDir() const { return "/media/"; }
    std::string mediaAbsolute() const { return baseDir() + mediaDir(); }
    std::string tmpDir() const;
    TMProvider* provider() const { return _provider.get(); }

private:
    friend class TM;
    friend class TM::Builder;
    using Bases = std::vector<std::pair<std::string, std::shared_ptr<Tdb>>>;   // dans l'ordre où elles ont été branchées

    TModeler();
    ~TModeler() = delete;                                                      // il vit autant que le programme
    static std::shared_ptr<Tdb> home(const Tclass& cls, const Bases& dbs, const std::map<std::string, std::string>& pkgs);
    static std::shared_ptr<Tdb> named(const Bases& dbs, const std::string& name);

    mutable std::shared_mutex _mutex;
    std::mutex _starting;
    Bases _dbs;
    std::map<std::string, std::string> _pkgs;
    std::map<std::string, TApp*> _apps;
    Callback _callback;
    std::shared_ptr<TSyncEngine> _sync;
    std::shared_ptr<TSecurityEngine> _security;
    std::shared_ptr<TAiEngine> _ai;
    // Un moteur remplacé reste en vie : un autre fil peut être en train de s'en servir.
    std::vector<std::shared_ptr<void>> _former;
    std::shared_ptr<TModelerListener> _listener;
    std::unique_ptr<TMProvider> _provider;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::modeler {
    using ::ai::tambo::tmodeler::TModeler;
}
