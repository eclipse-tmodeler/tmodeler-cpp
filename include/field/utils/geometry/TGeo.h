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
#include <vector>

#include "DrawingStyle.h"

namespace ai::tambo::tmodeler {

class Line;
class MultiPolygon;
class Polygon;
class Rect;
class Spot;

/**
 * Une forme sur une carte : un point, une ligne, un polygone, ou plusieurs. Sa classe exacte ([Spot], [Line], [Polygon]…) sert à
 * l'écrire ; une forme lue dans la base est un simple `TGeo`, que [asSpot], [asLine]… rendent sous sa classe.
 */
class TGeo {
public:
    enum class Type { Spot = 0, Line = 1, Polygon = 2, MultiPolygon = 3 };

    std::string filterFunction = "ST_GeomFromText";
    int srid = 4326;
    double _buffer = 0;
    DrawingStyle style;
    std::string label;
    Type type = Type::Spot;
    int bufferDistance = 5;
    int distanceThreshold = 10;
    /** Les points de la forme ; un point s'y trouve lui-même. */
    std::vector<Spot> spots;
    std::vector<Polygon> polygons;

    TGeo();
    explicit TGeo(Type t);
    TGeo(const TGeo& o);
    TGeo(TGeo&& o) noexcept;
    TGeo& operator=(const TGeo& o);
    TGeo& operator=(TGeo&& o) noexcept;
    virtual ~TGeo();

    /** Sans aucun point : elle ne s'écrit pas, et n'a pas de cadre. */
    bool isNull() const;
    void add(const Spot& s);
    /** Le cadre, droit, qui la contient. */
    Rect bound() const;

    bool isSpot() const { return type == Type::Spot; }
    bool isLine() const { return type == Type::Line; }
    bool isPolygon() const { return type == Type::Polygon; }
    bool isMultiPolygon() const { return type == Type::MultiPolygon; }
    /** Un polygone de quatre côtés droits. */
    bool isRect() const;

    Spot asSpot() const;
    Line asLine() const;
    Polygon asPolygon() const;
    Rect asRect() const;
    MultiPolygon asMultiPolygon() const;

    /** Le texte WKT : `POINT(9.7 4.05)`. Élargie ([buffer]), c'est un calcul de la base : `ST_Buffer(…)`. */
    std::string toString() const;
    static TGeo fromString(const std::string& text);

    /** Elle s'écrit comme un calcul de la base. */
    bool hasFunction() const { return _buffer != 0; }
    TGeo clone() const { return *this; }
    /** Élargie de [p] tout autour ; [buffered] rend une copie, et ne touche pas à celle-ci. */
    TGeo& buffer(double p) { _buffer = p; return *this; }
    TGeo buffer(double p) const { return buffered(p); }
    TGeo buffered(double p) const { TGeo g(*this); g._buffer = p; return g; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::TGeo;
}
