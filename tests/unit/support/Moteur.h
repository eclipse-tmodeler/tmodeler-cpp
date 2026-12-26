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

#include <sqlite3.h>

#include <db/TsqliteDriver.h>

namespace essais {

/** SQLite pour les essais : il n'attend pas le disque, et il sait compter ses écritures (COMMIT). */
class Moteur : public ai::tambo::tmodeler::TsqliteDriver {
public:
    bool open(const std::string& name) override { return TsqliteDriver::open(name) && TsqliteDriver::executeSQL("PRAGMA synchronous=OFF", {}); }
    /** Compte dans [n] les écritures qui suivent ; `nullptr` : ne compte plus. */
    void compte(int* n) { sqlite3_commit_hook(db, n ? [](void* v) { ++*static_cast<int*>(v); return 0; } : static_cast<int (*)(void*)>(nullptr), n); }
};

} // namespace essais
