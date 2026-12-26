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

#include "Line.h"

namespace ai::tambo::tmodeler {

/** Un contour fermé : le premier point y est remis à la fin. */
class Polygon : public Line {
public:
    Polygon() { type = Type::Polygon; }
    template <class... Spots>
    Polygon(const Spot& first, const Spots&... rest) : Polygon() { add(first, rest...); close(); }

    void close();
    bool isClosed() const { return size() >= 3 && first() == last(); }
    void validate() const;

    Polygon clone() const { return *this; }
    Polygon& buffer(double p) { _buffer = p; return *this; }
    Polygon buffer(double p) const { return buffered(p); }
    Polygon buffered(double p) const { Polygon g(*this); g._buffer = p; return g; }
};

/** Le même : à écrire dans un fichier qui inclut aussi `windows.h`, où `Polygon` est déjà une fonction. */
using TPolygon = Polygon;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::Polygon;
    using ::ai::tambo::tmodeler::TPolygon;
}
