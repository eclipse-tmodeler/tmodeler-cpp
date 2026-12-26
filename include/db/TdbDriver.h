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

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../core/Tany.h"

namespace ai::tambo::tmodeler {

/** Une ligne en train d'être lue. */
class Trow {
public:
    virtual ~Trow() = default;
    virtual int size() const = 0;
    virtual std::string name(int column) const = 0;
    /** Ce que contient cette colonne ; rien si elle est NULL. */
    virtual Tany cell(int column) const = 0;
};

/**
 * Des lignes à écrire, toutes avec les mêmes colonnes. Une valeur absente y est écrite NULL.
 * Une colonne géographique passe par une fonction de la base : [put] vaut alors `ST_GeomFromText(?, 4326)`.
 */
struct Tbatch {
    struct Column { std::string name; std::string put = "?"; };
    std::vector<Column> columns;
    std::vector<std::vector<Tany>> rows;
};

/** Le moteur d'une base : SQLite aujourd'hui. */
class TdbDriver {
public:
    using Each = std::function<void(const Trow& row)>;

    virtual ~TdbDriver() = default;
    virtual bool open(const std::string& dbName) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;
    /** Exécute ce texte ; chaque `?` reçoit une valeur, dans l'ordre. */
    virtual bool executeSQL(const std::string& sql, const std::vector<Tany>& values) = 0;
    bool executeSQL(const std::string& sql) { return executeSQL(sql, {}); }
    /** Lit ligne par ligne, sans rien garder. Faux si la base n'a pas compris la question. */
    virtual bool executeQuery(const std::string& sql, const std::vector<Tany>& values, const Each& each) = 0;
    /** Pour les outils : une ligne de texte par ligne lue, `name=Akwa city=Douala `. */
    std::string executeQuery(const std::string& sql);
    virtual std::int64_t lastInsertRowId() = 0;
    virtual bool deleteDatabase(const std::string& dbName) = 0;

    /** Tout, ou rien. Les clés des lignes créées arrivent dans [keys]. */
    bool executeInserts(const std::string& table, const Tbatch& batch, KeysType* keys = nullptr);
    /** Modifie la ligne dont la colonne [key] vaut [value]. */
    bool executeUpdate(const std::string& table, const std::vector<Tbatch::Column>& columns, std::vector<Tany> values, const std::string& key, const Tany& value);

    virtual bool createTable(const std::string& tableScript) { return executeSQL(tableScript); }
    virtual bool dropTable(const std::string& tableName) { return executeSQL("DROP TABLE IF EXISTS " + tableName); }
    virtual bool tableExists(const std::string& tableName);
    bool tableNotEmpty(const std::string& tableName);
    int tableSize(const std::string& tableName);
    /** Une ligne par colonne : `name TEXT`. */
    std::string tableSchema(const std::string& tableName);
    /** Le texte `CREATE TABLE`, sur une ligne, de chaque table qui a un `ON DELETE`. */
    std::vector<std::string> linkedScripts();

    /**
     * Plusieurs écritures en une seule : [begin], puis [commit] (tout est gardé) ou [rollback] (rien ne l'est).
     * Un moteur qui ne sait pas le faire garde ces réponses : chaque écriture reste seule.
     */
    virtual bool begin() { return false; }
    virtual bool commit() { return false; }
    virtual void rollback() {}
    /** Pourquoi la dernière écriture a été refusée, avec les mots du moteur ; vide s'il ne le dit pas. */
    virtual std::string lastError() const { return ""; }
    /** Il sait ranger et comparer des formes géographiques. */
    virtual bool isSpatial() const { return false; }
    std::int64_t last_insert_rowid() { return lastInsertRowId(); }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::Tbatch;
    using ::ai::tambo::tmodeler::TdbDriver;
    using ::ai::tambo::tmodeler::Trow;
}
