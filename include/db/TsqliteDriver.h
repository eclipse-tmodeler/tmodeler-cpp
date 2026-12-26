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

#include <map>
#include <mutex>
#include <string>

#include "TdbDriver.h"

struct sqlite3;
struct sqlite3_stmt;

namespace ai::tambo::tmodeler {

/** SQLite. Le fichier est `<nom>.db` ; un nom qui a déjà son extension, et `:memory:`, restent tels quels. */
class TsqliteDriver : public TdbDriver {
public:
    TsqliteDriver() = default;
    ~TsqliteDriver() override;
    TsqliteDriver(const TsqliteDriver&) = delete;
    TsqliteDriver& operator=(const TsqliteDriver&) = delete;

    using TdbDriver::executeQuery;
    using TdbDriver::executeSQL;
    bool open(const std::string& dbName) override;
    void close() override;
    bool isOpen() const override { return db != nullptr; }
    bool executeSQL(const std::string& sql, const std::vector<Tany>& values) override;
    bool executeQuery(const std::string& sql, const std::vector<Tany>& values, const Each& each) override;
    std::int64_t lastInsertRowId() override;
    bool deleteDatabase(const std::string& dbName) override;
    bool begin() override;
    bool commit() override;
    void rollback() override;
    std::string lastError() const override;

    static std::string fileOf(const std::string& dbName);

protected:
    bool fail();
    sqlite3* db = nullptr;

private:
    class Use;
    sqlite3_stmt* take(const std::string& sql, const std::vector<Tany>& values);
    void giveBack(const std::string& sql, sqlite3_stmt* s, bool keep);
    void forget();

    /** Les requêtes déjà comprises par SQLite, prêtes à resservir avec d'autres valeurs. */
    std::multimap<std::string, sqlite3_stmt*> _ready;
    mutable std::mutex _lock;
    std::string _failure;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::TsqliteDriver;
}
