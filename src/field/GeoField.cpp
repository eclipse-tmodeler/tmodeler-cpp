/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/advanced/GeoField.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "db/TtableField.h"

namespace ai::tambo::tmodeler {

const GeoField::Shape& GeoField::shape() const {
    static const Shape usual;
    const auto* mine = static_cast<const Shape*>(settings().more.get());
    return mine ? *mine : usual;
}

GeoField::Shape& GeoField::reshape() {
    auto mine = std::make_shared<Shape>(shape());
    Shape& r = *mine;
    edit().more = std::move(mine);
    return r;
}

GeoField& GeoField::type(Type v) { reshape().type = v; return *this; }
GeoField& GeoField::srid(int v) { reshape().srid = v; return *this; }
GeoField& GeoField::dim(int v) { if (v >= 2) reshape().dim = v; return *this; }
GeoField& GeoField::measure(bool v) { reshape().measure = v; return *this; }
GeoField& GeoField::spatialIndex(bool v) { reshape().index = v; return *this; }

namespace {

const std::pair<GeoField::Type, const char*> NAMES[] = {
    { GeoField::POINT, "POINT" }, { GeoField::LINESTRING, "LINESTRING" }, { GeoField::POLYGON, "POLYGON" },
    { GeoField::MULTIPOINT, "MULTIPOINT" }, { GeoField::MULTILINESTRING, "MULTILINESTRING" }, { GeoField::MULTIPOLYGON, "MULTIPOLYGON" },
    { GeoField::GEOMETRYCOLLECTION, "GEOMETRYCOLLECTION" }, { GeoField::GEOMETRY, "GEOMETRY" },
};

} // namespace

std::string GeoField::typeToStr(Type type) {
    for (const auto& [t, name] : NAMES) if (t == type) return name;
    return "GEOMETRY";
}

GeoField::Type GeoField::typeFromStr(const std::string& text) {
    std::string up = text;
    std::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    for (const auto& [t, name] : NAMES) if (up == name) return t;
    return GEOMETRY;
}

// ---------------------------------------------------------------- la valeur

Tany GeoField::column(const TGeo& v) const {
    if (v.isNull()) return {};
    if (v.hasFunction()) throw std::invalid_argument("une forme élargie (`buffer`) se compare, elle ne se range pas");
    return Tany(v.toString());
}

TGeo GeoField::fromColumn(const Tany& cell) const {
    const std::string text = cellText(cell);
    return text.empty() ? TGeo() : TGeo::fromString(text);
}

void GeoField::setValue(Tany v) {
    const auto* s = std::get_if<std::string>(&v);
    if (!s || s->empty()) _value = Tany();
    else _value = std::move(v);
}

void GeoField::describe(TtableField& column) const {
    const Shape& s = shape();
    column.geoType(typeToStr(s.type)).geoSrid(s.srid).geoDim(s.dim).geoMeasure(s.measure).geoSpatialIndex(s.index);
}

std::string GeoField::toSql() const { return "ST_GeomFromText(?, " + std::to_string(shape().srid) + ")"; }

// ---------------------------------------------------------------- dans une requête

std::string GeoField::read(const TGeo& v) const {
    if (v.hasFunction()) {
        TGeo g(v);
        g.srid = shape().srid;
        return g.toString();
    }
    return v.filterFunction + "('" + v.toString() + "', " + std::to_string(shape().srid) + ")";
}

Tx GeoField::where(Top op, const TGeo& v) const {
    Tx x(this, op, Tany(v.toString()));
    x.geoValue = read(v);
    return x;
}

GeoField GeoField::calc(Top op, const TGeo* with) const {
    return marked(Top::NONE, std::string(opToString(op)) + "(%" + (with ? ", " + read(*with) : "") + ")");
}

} // namespace ai::tambo::tmodeler
