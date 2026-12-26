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

#include "TsqliteDriver.h"

namespace ai::tambo::tmodeler {

/** SQLite avec l'extension SpatiaLite, cherchée à côté du programme (`mod_spatialite`) : elle range et compare les formes géographiques. */
class TspatialiteDriver : public TsqliteDriver {
public:
    bool open(const std::string& dbName) override;
    bool dropTable(const std::string& tableName) override;
    bool isSpatial() const override { return true; }
    bool ensureSpatialMetadataInitialized();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::TspatialiteDriver;
}
