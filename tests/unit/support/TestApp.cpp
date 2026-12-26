/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "TestApp.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <mutex>

#include <sqlite3.h>

#include <core/Log.h>
#include "Moteur.h"

namespace essais {

static std::string owner;

void TestApp::ready() {
    static const bool started = [] {
        TModeler::start().connect(Tdb::Builder().driver(std::make_unique<Moteur>()).dbDir(dossier("tests")).dbName("tests")
            .accept(Author().clazz().getPackage()).accept(Tstate().clazz().getPackage()).start());
        return true;
    }();
    (void)started;
}

void TestApp::reset() {
    owner.clear();
    inData([] { Book::tms.clear(); Tag::tms.clear(); Author::tms.clear(); Note::tms.clear(); });
}

void TestApp::seedOnce(const std::string& who, const std::function<void()>& seed) {
    if (owner == who) return;
    reset();
    seed();
    owner = who;
}

std::string journal(const std::function<void()>& f) {
    std::string all;
    std::mutex lock;
    Log::to([&](const std::string& line) { const std::lock_guard<std::mutex> g(lock); all += line + "\n"; });
    try { f(); } catch (...) { Log::to(nullptr); throw; }
    Log::to(nullptr);
    return all;
}

std::string dossier(const std::string& nom) {
    // Le premier qui crée le dossier le garde : deux programmes d'essais lancés au même instant ne partagent jamais une base.
    static int n = 0;
    std::filesystem::path dir;
    do dir = std::filesystem::temp_directory_path() / ("tmodeler-" + nom + "-" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + "-" + std::to_string(++n));
    while (!std::filesystem::create_directory(dir));
    return dir.generic_string();
}

std::int64_t vuDehors(const Tdb& db, const std::string& sql) {
    sqlite3* other = nullptr;
    sqlite3_stmt* s = nullptr;
    std::int64_t r = -1;
    if (sqlite3_open(TsqliteDriver::fileOf(db.dbDir + "/" + db.dbName).c_str(), &other) == SQLITE_OK && sqlite3_prepare_v2(other, sql.c_str(), -1, &s, nullptr) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) r = sqlite3_column_int64(s, 0);
    else ADD_FAILURE() << (other ? sqlite3_errmsg(other) : "base illisible") << " : " << sql;
    sqlite3_finalize(s);
    sqlite3_close(other);
    return r;
}

std::shared_ptr<Tdb> autreBase(const std::string& package, std::unique_ptr<TdbDriver> driver) {
    if (!driver) driver = std::make_unique<Moteur>();
    std::shared_ptr<Tdb> db = Tdb::Builder().driver(std::move(driver)).dbDir(dossier("autre")).dbName("base").accept(package).start();
    TModeler::start().connect(db);
    return db;
}

Author author(const std::string& name, std::int64_t age, double rating, bool active) {
    Author a;
    std::string low = name;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    a.name = name;
    a.email = low + "@example.com";
    a.age = age;
    a.rating = rating;
    a.active = active;
    return a;
}

Book book(const std::string& title, std::int64_t pages, Status status, const Author* by) {
    Book b;
    b.title = title;
    b.pages = pages;
    b.status = status;
    if (by) b.author = *by;
    return b;
}

Tag tag(const std::string& label) { Tag t; t.label = label; return t; }

void seedAuthors() {
    inData([] {
        for (Author a : { author("Alice", 30, 4.5), author("Bob", 25, 3.0), author("Carol", 35, 5.0), author("Dave", 40, 2.0, false), author("Eve", 22, 4.0), author("Frank", 30, 3.5) }) a.save();
    });
}

} // namespace essais
