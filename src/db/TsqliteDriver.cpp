/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/TsqliteDriver.h"

#include <sqlite3.h>

#include <cstdio>
#include <cstring>

#include "core/Log.h"

namespace ai::tambo::tmodeler {

namespace {

constexpr std::size_t KEPT = 64;                // requêtes gardées prêtes, au plus
constexpr int WAIT = 3000;                      // ms : un autre programme écrit dans le même fichier

class SqliteRow : public Trow {
public:
    explicit SqliteRow(sqlite3_stmt* s) : _s(s), _size(sqlite3_column_count(s)) {}
    int size() const override { return _size; }
    std::string name(int i) const override { const char* n = sqlite3_column_name(_s, i); return n ? n : ""; }
    Tany cell(int i) const override {
        switch (sqlite3_column_type(_s, i)) {
            case SQLITE_INTEGER: return Tany(static_cast<std::int64_t>(sqlite3_column_int64(_s, i)));
            case SQLITE_FLOAT: return Tany(sqlite3_column_double(_s, i));
            case SQLITE_NULL: return Tany();
            default: {
                const void* p = sqlite3_column_blob(_s, i);
                return Tany(std::string(static_cast<const char*>(p), p ? sqlite3_column_bytes(_s, i) : 0));
            }
        }
    }

private:
    sqlite3_stmt* _s;
    int _size;
};

void bind(sqlite3_stmt* s, int at, const Tany& v) {
    if (auto i = std::get_if<std::int64_t>(&v)) sqlite3_bind_int64(s, at, *i);
    else if (auto d = std::get_if<double>(&v)) sqlite3_bind_double(s, at, *d);
    else if (auto t = std::get_if<std::string>(&v)) sqlite3_bind_text(s, at, t->data(), static_cast<int>(t->size()), SQLITE_STATIC);
    else sqlite3_bind_null(s, at);
}

} // namespace

TsqliteDriver::~TsqliteDriver() { TsqliteDriver::close(); }

std::string TsqliteDriver::fileOf(const std::string& dbName) {
    if (dbName.empty() || dbName == ":memory:") return ":memory:";
    const std::size_t slash = dbName.find_last_of("/\\"), dot = dbName.find_last_of('.');
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        const std::string end = dbName.substr(dot);
        if (end == ".db" || end == ".sqlite" || end == ".sqlite3" || end == ".db3") return dbName;
    }
    return dbName + ".db";
}

bool TsqliteDriver::open(const std::string& dbName) {
    close();
    const std::string file = fileOf(dbName);
    if (sqlite3_open_v2(file.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX | SQLITE_OPEN_URI, nullptr) != SQLITE_OK) {
        Log::tm("base " + file + " impossible à ouvrir : " + (db ? sqlite3_errmsg(db) : "mémoire insuffisante"));
        sqlite3_close(db);
        db = nullptr;
        return false;
    }
    sqlite3_busy_timeout(db, WAIT);
    return true;
}

void TsqliteDriver::close() {
    if (!db) return;
    forget();
    sqlite3_close_v2(db);                       // attend qu'une lecture en cours finisse
    db = nullptr;
}

bool TsqliteDriver::fail() {
    std::lock_guard<std::mutex> g(_lock);
    _failure = db ? sqlite3_errmsg(db) : "base fermée";
    return false;
}

std::string TsqliteDriver::lastError() const {
    std::lock_guard<std::mutex> g(_lock);
    return _failure;
}

// ---------------------------------------------------------------- les requêtes prêtes

sqlite3_stmt* TsqliteDriver::take(const std::string& sql, const std::vector<Tany>& values) {
    if (!values.empty()) {
        std::lock_guard<std::mutex> g(_lock);
        const auto it = _ready.find(sql);
        if (it != _ready.end()) {
            sqlite3_stmt* s = it->second;
            _ready.erase(it);
            return s;
        }
    }
    sqlite3_stmt* s = nullptr;
    sqlite3_prepare_v2(db, sql.c_str(), static_cast<int>(sql.size()) + 1, &s, nullptr);
    return s;
}

void TsqliteDriver::giveBack(const std::string& sql, sqlite3_stmt* s, bool keep) {
    sqlite3_reset(s);
    if (!keep) {
        sqlite3_finalize(s);
        return;
    }
    sqlite3_clear_bindings(s);
    std::lock_guard<std::mutex> g(_lock);
    if (_ready.size() >= KEPT) {
        sqlite3_finalize(_ready.begin()->second);
        _ready.erase(_ready.begin());
    }
    _ready.emplace(sql, s);
}

void TsqliteDriver::forget() {
    std::lock_guard<std::mutex> g(_lock);
    for (const auto& [sql, s] : _ready) sqlite3_finalize(s);
    _ready.clear();
}

// ---------------------------------------------------------------- écrire et lire

bool TsqliteDriver::executeSQL(const std::string& sql, const std::vector<Tany>& values) {
    if (!db) return fail();
    if (values.empty()) {                       // plusieurs ordres peuvent se suivre dans le même texte
        const char* at = sql.c_str();
        while (*at) {
            sqlite3_stmt* s = nullptr;
            const char* next = nullptr;
            if (sqlite3_prepare_v2(db, at, -1, &s, &next) != SQLITE_OK) return fail();
            at = next;
            if (!s) continue;                   // des espaces ou un commentaire
            int rc;
            while ((rc = sqlite3_step(s)) == SQLITE_ROW) {}
            if (rc != SQLITE_DONE) fail();
            sqlite3_finalize(s);
            if (rc != SQLITE_DONE) return false;
        }
        return true;
    }
    sqlite3_stmt* s = take(sql, values);
    if (!s) return fail();
    for (std::size_t i = 0; i < values.size(); i++) bind(s, static_cast<int>(i) + 1, values[i]);
    int rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) {}
    if (rc != SQLITE_DONE) fail();
    giveBack(sql, s, true);
    return rc == SQLITE_DONE;
}

bool TsqliteDriver::executeQuery(const std::string& sql, const std::vector<Tany>& values, const Each& each) {
    if (!db) return fail();
    sqlite3_stmt* s = take(sql, values);
    if (!s) return fail();
    struct Back {                               // rendue même si [each] lève une erreur
        TsqliteDriver& d; const std::string& sql; sqlite3_stmt* s; bool keep;
        ~Back() { d.giveBack(sql, s, keep); }
    } back{ *this, sql, s, !values.empty() };
    for (std::size_t i = 0; i < values.size(); i++) bind(s, static_cast<int>(i) + 1, values[i]);
    const SqliteRow row(s);
    int rc;
    while ((rc = sqlite3_step(s)) == SQLITE_ROW) each(row);
    return rc == SQLITE_DONE || fail();
}

std::int64_t TsqliteDriver::lastInsertRowId() { return db ? sqlite3_last_insert_rowid(db) : 0; }

bool TsqliteDriver::begin() { return executeSQL("BEGIN", {}); }
bool TsqliteDriver::commit() { return executeSQL("COMMIT", {}); }
void TsqliteDriver::rollback() {
    if (db && !sqlite3_get_autocommit(db)) {    // SQLite a pu tout annuler lui-même
        const std::string why = lastError();
        executeSQL("ROLLBACK", {});
        std::lock_guard<std::mutex> g(_lock);
        _failure = why;
    }
}

bool TsqliteDriver::deleteDatabase(const std::string& dbName) { return std::remove(fileOf(dbName).c_str()) == 0; }

} // namespace ai::tambo::tmodeler
