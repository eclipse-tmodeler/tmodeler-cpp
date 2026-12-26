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

#include <string>

#include "../core/Tany.h"

namespace ai::tambo::tmodeler {

/** Une colonne d'une table, et le texte SQL qui la crée. */
class TtableField {
public:
    TtableField(std::string name, std::string type) : _name(std::move(name)), _type(std::move(type)) {}

    std::string toScript() const;
    /** Ajoute la colonne à une table déjà remplie : SQLite y refuse `UNIQUE`, et `NOT NULL` sans valeur par défaut. */
    std::string toAddScript(const std::string& table) const;
    std::string toGeoScript(const std::string& table) const;
    std::string toGeoSpatialIndexScript(const std::string& table) const;
    /** L'index de cette colonne : la base trouve les lignes sans lire toute la table. */
    std::string toIndexScript(const std::string& table) const;
    std::string toForeignScript() const;

    const std::string& name() const { return _name; }
    const std::string& type() const { return _type; }
    const Tany& defaultValue() const { return _default; }
    const std::string& constraints() const { return _constraints; }
    const std::string& targetTable() const { return _targetTable; }
    const std::string& onDelete() const { return _onDelete; }
    bool isGeo() const { return !_geoType.empty(); }
    int geoSrid() const { return _geoSrid; }
    bool isSpatialIndex() const { return _geoSpatialIndex; }
    bool isIndexed() const { return _indexed; }
    bool isTextField() const { return _type == "TEXT"; }

    TtableField& defaultValue(Tany v) { _default = std::move(v); return *this; }
    TtableField& constraints(std::string v) { _constraints = std::move(v); return *this; }
    TtableField& maxlen(int v) { _maxlen = v; return *this; }
    TtableField& targetTable(std::string v) { _targetTable = std::move(v); return *this; }
    TtableField& targetField(std::string v) { _targetField = std::move(v); return *this; }
    TtableField& onDelete(std::string v) { _onDelete = std::move(v); return *this; }
    TtableField& indexed(bool v) { _indexed = v; return *this; }
    TtableField& geoType(std::string v) { _geoType = std::move(v); return *this; }
    TtableField& geoSrid(int v) { _geoSrid = v; return *this; }
    TtableField& geoDim(int v) { _geoDim = v; return *this; }
    TtableField& geoMeasure(bool v) { _geoMeasure = v; return *this; }
    TtableField& geoSpatialIndex(bool v) { _geoSpatialIndex = v; return *this; }

private:
    std::string _name, _type, _constraints, _targetTable, _targetField, _onDelete, _geoType;
    Tany _default;
    int _maxlen = 0, _geoSrid = 0, _geoDim = 0;
    bool _geoMeasure = false, _geoSpatialIndex = false, _indexed = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::TtableField;
}
