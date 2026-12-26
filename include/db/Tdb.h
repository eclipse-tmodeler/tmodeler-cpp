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

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "Ttable.h"
#include "TdbDriver.h"

namespace ai::tambo::tmodeler {

class TFilterBuilder;
class TServerConfigBase;
class Tx;

/** Une base de l'application : ses tables, ses abonnés, et tout ce qui s'y écrit. */
class Tdb {
public:
    explicit Tdb(std::unique_ptr<TdbDriver> driver);
    virtual ~Tdb();
    Tdb(const Tdb&) = delete;
    Tdb& operator=(const Tdb&) = delete;

    /** Où vit le fichier de la base : [dbName], dans [dbDir] s'il est donné. */
    std::string dbDir, dbName, mediaDir, serverHost;
    bool autoServe = false;
    std::shared_ptr<TServerConfigBase> serverConfig;
    std::vector<std::string> packages;
    // Leurs noms avant l'alignement sur Kotlin.
    std::string &_dbDir = dbDir, &_dbName = dbName, &_mediaDir = mediaDir, &_serverHost = serverHost;

    virtual bool open();
    void close();
    TdbDriver& driver() { return *_driver; }

    // ------------------------------------------------------------ les tables
    /** La table de ce nom, si elle est décrite. */
    std::shared_ptr<Ttable> table(const std::string& name) const;
    std::vector<std::shared_ptr<Ttable>> tables() const;
    /** La même, seulement si elle est aussi contrôlée dans la base : il n'y a alors plus rien à préparer. */
    std::shared_ptr<Ttable> known(const std::string& name) const;
    virtual bool tableExists(const std::string& name);
    /**
     * Crée la table, ou contrôle celle qui est déjà là. Si un autre fil est en train d'écrire, on ne l'attend pas : la table est décrite,
     * et contrôlée avant le prochain usage de la base.
     */
    virtual bool createTable(std::shared_ptr<Ttable> table);
    virtual bool dropTable(const std::string& name, const KeysType& keys);
    bool tableNotEmpty(const std::string& name);
    int tableSize(const std::string& name);
    virtual bool tableSaves(const std::string& name) const { return table(name) != nullptr; }
    /**
     * Une autre base rangeait ce modèle, c'est maintenant celle-ci (nouvelle session, nouvelle version, base branchée après le premier usage) :
     * elle reprend la table, créée ou contrôlée avant le prochain usage, et ses abonnés.
     */
    void take(const Ttable& from);
    /** Pose, une seule fois, un index sur plusieurs colonnes ensemble. */
    void index(const std::string& name, const std::vector<std::string>& columns);
    /** Les liens de cette base qui ont un `onDelete`. */
    std::vector<TtableLink> links();

    // ------------------------------------------------------------ lire et écrire
    bool executeSQL(const std::string& sql);
    bool executeSQL(const std::string& sql, const std::vector<Tany>& values);
    bool executeInserts(const std::string& table, const Tbatch& batch, KeysType* keys = nullptr);
    bool executeUpdate(const std::string& table, const std::vector<Tbatch::Column>& columns, const std::vector<Tany>& values, const std::string& key, const Tany& value);
    bool executeQuery(const std::string& sql, const std::vector<Tany>& values, const TdbDriver::Each& each);
    /** Pour les outils : une ligne de texte par ligne lue, `name=Akwa city=Douala `. */
    std::string executeQuery(const std::string& sql);
    /** Quelques colonnes des lignes choisies, telles quelles : aucun objet créé, aucun lien suivi. */
    std::vector<std::vector<Tany>> rows(const std::string& table, const std::vector<std::string>& columns, const Tx& where);
    std::int64_t lastInsertRowId() { return _driver->lastInsertRowId(); }
    std::int64_t last_insert_rowid() { return lastInsertRowId(); }
    std::string lastError() const { return _driver->lastError(); }

    // ------------------------------------------------------------ les abonnés
    void addObserver(const std::string& modelName, const std::shared_ptr<TModelObserver>& observer);
    void removeObserver(const std::string& modelName, const std::shared_ptr<TModelObserver>& observer);
    void notifyChange(const std::string& modelName, const KeysType& keys, bool onCreate = false, bool onUpdate = false, bool onDelete = false);
    void notifyServer(const std::string& modelName, const KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config,
        bool onServeCreate, bool onServeUpdate, bool onServeDelete, bool onServeRefresh);

    enum class Type { SQLITE, SPATIALITE, MYSQL, POSTGRESQL };
    class Builder {
    public:
        Builder& type(Type v);
        /** Un moteur écrit par l'application. */
        Builder& driver(std::unique_ptr<TdbDriver> v);
        /** Les modèles de ce package vont dans cette base. */
        Builder& accept(const std::string& pkg) { made().packages.push_back(pkg); return *this; }
        Builder& dbDir(const std::string& v) { made().dbDir = v; return *this; }
        Builder& dbName(const std::string& v) { made().dbName = v; return *this; }
        Builder& autoServe(bool v = true) { made().autoServe = v; return *this; }
        Builder& mediaDir(const std::string& v) { made().mediaDir = v; return *this; }
        Builder& host(const std::string& v) { made().serverHost = v; return *this; }
        Builder& server(std::shared_ptr<TServerConfigBase> v) { made().serverConfig = std::move(v); return *this; }
        std::unique_ptr<Tdb> start() { return get(); }
        std::unique_ptr<Tdb> get() { made(); return std::move(_db); }

    private:
        /** SQLite, sauf demande contraire. */
        Tdb& made() { if (!_db) type(Type::SQLITE); return *_db; }
        std::unique_ptr<Tdb> _db;
    };

private:
    friend class TdbAtomic;
    bool install(const std::vector<std::shared_ptr<Ttable>>& tables);
    bool install(const std::shared_ptr<Ttable>& table);
    bool build(const Ttable& table);
    void upgrade(Ttable& table);
    void ready();

public:
    // Appelés par TdbAtomic.
    bool begin() { return _driver->begin(); }
    bool commit();
    void rollback();

private:
    std::unique_ptr<TdbDriver> _driver;
    mutable std::mutex _lock;                                       // les listes du dessous, jamais tenu pendant une requête
    std::map<std::string, std::shared_ptr<Ttable>> _tables;
    /** Celles déjà contrôlées dans la base : elle n'est plus interrogée pour chaque objet lu ou enregistré. */
    std::set<std::string> _checked;
    /** Celles contrôlées pendant l'enregistrement en cours : à refaire s'il est annulé. */
    std::vector<std::shared_ptr<Ttable>> _recent;
    /** Celles décrites pendant qu'un autre fil écrivait : contrôlées avant le prochain usage de la base. */
    std::vector<std::shared_ptr<Ttable>> _late;
    std::atomic<bool> _isLate{ false };
    /** Les liens de cette base qui ont un `onDelete` ; relus quand une table arrive ou change. */
    std::shared_ptr<const std::vector<TtableLink>> _links;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::Tdb;
}
