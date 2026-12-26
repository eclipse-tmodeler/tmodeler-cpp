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

#include "../base/TField.h"
#include "../utils/geometry/Geometry.h"

namespace ai::tambo::tmodeler {

/**
 * Une position ou une forme sur une carte : `GeoField position = GeoField().type(GeoField::POINT);`, `stop.position = Spot(9.7, 4.05)`.
 * Elle se range dans une base qui connaît les formes (`Tdb::Type::SPATIALITE`), et s'y compare :
 * `Stop::tms.filter([&](auto& s) { return s.position.inside(quartier); })`, `+s.position.distance(ici)`.
 */
class GeoField : public TField<GeoField, TGeo> {
public:
    enum Type { POINT, LINESTRING, POLYGON, MULTIPOINT, MULTILINESTRING, MULTIPOLYGON, GEOMETRYCOLLECTION, GEOMETRY };

    GeoField() : TField(TFtype::TEXT) {}
    using TField::operator=;

    bool isGeo() const override { return true; }
    /** La forme, écrite en texte (`POINT(9.7 4.05)`) ; un texte est une forme déjà écrite. */
    Tany column(const TGeo& v) const;
    Tany column(const std::string& wkt) const { return Tany(wkt); }
    Tany column(const char* wkt) const { return wkt ? Tany(std::string(wkt)) : Tany(); }
    TGeo fromColumn(const Tany& cell) const;
    void setValue(Tany v) override;
    void describe(TtableField& column) const override;
    std::string toSql() const override;
    std::string fromSql(const std::string& column) const override { return "AsText(" + column + ")"; }

    TGeo geo() const { return get(); }
    operator Spot() const { return get().asSpot(); }
    operator Line() const { return get().asLine(); }
    operator Polygon() const { return get().asPolygon(); }
    operator Rect() const { return get().asRect(); }
    operator MultiPolygon() const { return get().asMultiPolygon(); }

    // ------------------------------------------------------------ les réglages

    GeoField& type(Type v);
    GeoField& type(const std::string& v) { return type(typeFromStr(v)); }
    /** Le système de coordonnées ; 4326 = longitude et latitude. */
    GeoField& srid(int v);
    GeoField& dim(int v);
    GeoField& measure(bool v);
    GeoField& spatialIndex(bool v = true);

    Type geoType() const { return shape().type; }
    int srid() const { return shape().srid; }
    int dim() const { return shape().dim; }
    bool measure() const { return shape().measure; }
    bool spatialIndex() const { return shape().index; }

    static std::string typeToStr(Type type);
    static Type typeFromStr(const std::string& text);

    // ------------------------------------------------------------ les conditions

    Tx equals(const TGeo& v) const { return where(Top::ST_Equals, v); }
    /** Les formes qui contiennent [content]. */
    Tx contains(const TGeo& content) const { return where(Top::ST_Contains, content); }
    /** Les formes qui sont dans [container]. */
    Tx inside(const TGeo& container) const { return where(Top::ST_Within, container); }
    Tx intersects(const TGeo& v) const { return where(Top::ST_Intersects, v); }
    /** Compare seulement les cadres : la seule condition qui passe par l'index. */
    Tx intersectsMbr(const TGeo& v) const { return where(Top::MbrIntersects, v); }
    Tx index(const TGeo& v) const { return intersectsMbr(v); }
    /** Les cadres d'abord, par l'index ; puis les formes elles-mêmes. */
    Tx intersectsOpt(const TGeo& v) const { return index(v) && intersects(v); }
    Tx dWithin(const TGeo& v) const { return where(Top::ST_DWithin, v); }
    Tx touches(const TGeo& v) const { return where(Top::ST_Touches, v); }
    Tx crosses(const TGeo& v) const { return where(Top::ST_Crosses, v); }
    Tx overlaps(const TGeo& v) const { return where(Top::ST_Overlaps, v); }
    Tx disjoint(const TGeo& v) const { return where(Top::ST_Disjoint, v); }

    /** Une forme se compare par la base ([equals]) ; un nombre ou un texte, au résultat d'un calcul. */
    template <class V, Taccepts<GeoField, V> = 0>
    Tx operator==(const V& v) const {
        if constexpr (std::is_base_of_v<TGeo, V>) return v.isNull() ? isNull() : equals(v);
        else return TField::operator==(v);
    }
    template <class V, Taccepts<GeoField, V> = 0>
    Tx operator!=(const V& v) const {
        if constexpr (std::is_base_of_v<TGeo, V>) return !(*this == v);
        else return TField::operator!=(v);
    }
    Tx operator==(std::nullptr_t) const { return isNull(); }
    Tx operator!=(std::nullptr_t) const { return !isNull(); }

    // ------------------------------------------------------------ les calculs de la base
    // Chacun rend une copie marquée du champ, à comparer ou à trier : `s.position.distance(ici) < 0.01`, `+s.position.distance(ici)`.

    GeoField distance(const TGeo& v) const { return calc(Top::ST_Distance, &v); }
    GeoField azimuth(const TGeo& v) const { return calc(Top::ST_Azimuth, &v); }
    GeoField length() const { return calc(Top::ST_Length); }
    GeoField area() const { return calc(Top::ST_Area); }
    GeoField perimeter() const { return calc(Top::ST_Perimeter); }
    GeoField xCoord() const { return calc(Top::ST_X); }
    GeoField yCoord() const { return calc(Top::ST_Y); }
    GeoField pointsCount() const { return calc(Top::ST_NumPoints); }
    GeoField dimension() const { return calc(Top::ST_Dimension); }
    GeoField geometryType() const { return calc(Top::ST_GeometryType); }
    GeoField isClosed() const { return calc(Top::ST_IsClosed); }

    /** Le résultat d'un calcul se compare à un nombre. */
    template <class N, std::enable_if_t<std::is_arithmetic_v<N>, int> = 0>
    Tany column(N v) const { if constexpr (std::is_integral_v<N>) return Tany(static_cast<std::int64_t>(v)); else return Tany(static_cast<double>(v)); }

private:
    struct Shape {
        Type type = GEOMETRY;
        int srid = 4326;
        int dim = 2;
        bool measure = false;
        bool index = true;
    };
    const Shape& shape() const;
    Shape& reshape();
    /** Le calcul de la base qui donne la forme [v] : `ST_GeomFromText('POINT(9.7 4.05)', 4326)`. */
    std::string read(const TGeo& v) const;
    Tx where(Top op, const TGeo& v) const;
    GeoField calc(Top op, const TGeo* with = nullptr) const;
};

/** L'ancien nom d'un champ dont la forme est un point. */
using GeoPoint = GeoField;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::GeoField;
    using ::ai::tambo::tmodeler::GeoPoint;
}
