/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/TspatialiteDriver.h"

#include <sqlite3.h>

#include "core/Log.h"

namespace ai::tambo::tmodeler {

bool TspatialiteDriver::open(const std::string& dbName) {
    if (!TsqliteDriver::open(dbName)) return false;
    char* why = nullptr;
    sqlite3_enable_load_extension(db, 1);
    const bool loaded = sqlite3_load_extension(db, "mod_spatialite", nullptr, &why) == SQLITE_OK;
    sqlite3_enable_load_extension(db, 0);
    if (!loaded) {
        Log::tm(std::string("SpatiaLite introuvable (mod_spatialite, à poser à côté du programme) : ") + (why ? why : ""));
        sqlite3_free(why);
        close();
        return false;
    }
    return ensureSpatialMetadataInitialized();
}

bool TspatialiteDriver::ensureSpatialMetadataInitialized() {
    return tableExists("spatial_ref_sys") || executeSQL("SELECT InitSpatialMetadata(1)", {});
}

bool TspatialiteDriver::dropTable(const std::string& tableName) {
    std::vector<std::string> columns;
    executeQuery("SELECT f_geometry_column FROM geometry_columns WHERE f_table_name = lower(" + sqlLiteral(Tany(tableName)) + ")", {},
        [&](const Trow& row) { columns.push_back(cellText(row.cell(0))); });
    for (const std::string& c : columns) {
        const std::string both = sqlLiteral(Tany(tableName)) + ", " + sqlLiteral(Tany(c));
        executeSQL("SELECT DisableSpatialIndex(" + both + ")", {});
        executeSQL("DROP TABLE IF EXISTS idx_" + tableName + "_" + c, {});
        executeSQL("SELECT DiscardGeometryColumn(" + both + ")", {});
    }
    return TsqliteDriver::dropTable(tableName);
}

} // namespace ai::tambo::tmodeler
