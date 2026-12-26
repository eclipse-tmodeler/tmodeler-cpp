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

#include "Polygon.h"

namespace ai::tambo::tmodeler {

/** Un rectangle droit, donné par ses quatre coins, l'un après l'autre. */
class Rect : public Polygon {
public:
    Rect() = default;
    Rect(const Spot& a, const Spot& b, const Spot& c, const Spot& d);

    double xmin() const;
    double xmax() const;
    double ymin() const;
    double ymax() const;
    /** Son centre. */
    Spot gravity() const { return { (xmin() + xmax()) / 2.0, (ymin() + ymax()) / 2.0 }; }
    /** Le cadre de [l] touche-t-il ce rectangle ? */
    bool cross(const TGeo& l) const;
    /** Le cadre de [l] est-il entièrement dedans ? */
    bool contains(const TGeo& l) const;
    Rect bound() const { return *this; }
    double area() const;

    Rect clone() const { return *this; }
    Rect& buffer(double p) { _buffer = p; return *this; }
    Rect buffer(double p) const { return buffered(p); }
    Rect buffered(double p) const { Rect g(*this); g._buffer = p; return g; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::Rect;
}
