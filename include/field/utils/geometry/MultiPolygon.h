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

#include "Rect.h"

namespace ai::tambo::tmodeler {

/** Plusieurs polygones : une ville et ses îles. */
class MultiPolygon : public TGeo {
public:
    MultiPolygon() : TGeo(Type::MultiPolygon) {}
    template <class... Polygons>
    MultiPolygon(const Polygon& first, const Polygons&... rest) : MultiPolygon() { add(first, rest...); }

    template <class... Polygons>
    void add(const Polygon& first, const Polygons&... rest) { polygons.push_back(first); (polygons.push_back(rest), ...); }
    const Polygon& get(int i) const { return polygons.at(static_cast<std::size_t>(i)); }
    Polygon& get(int i) { return polygons.at(static_cast<std::size_t>(i)); }
    int size() const { return static_cast<int>(polygons.size()); }
    void clear() { polygons.clear(); }
    const std::vector<Polygon>& all() const { return polygons; }

    MultiPolygon clone() const { return *this; }
    MultiPolygon& buffer(double p) { _buffer = p; return *this; }
    MultiPolygon buffer(double p) const { return buffered(p); }
    MultiPolygon buffered(double p) const { MultiPolygon g(*this); g._buffer = p; return g; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::MultiPolygon;
}
