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

#include "TGeo.h"

namespace ai::tambo::tmodeler {

/** Un point : `Spot(9.7, 4.05)`. */
class Spot : public TGeo {
public:
    double x = 0;
    double y = 0;

    Spot() : TGeo(Type::Spot) {}
    Spot(double _x, double _y);

    bool operator==(const Spot& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Spot& o) const { return !(*this == o); }

    /** Le point du segment [a][b] le plus proche de celui-ci. */
    Spot projection(const Spot& a, const Spot& b) const;
    double distance(const Spot& other) const;

    Spot clone() const { return *this; }
    Spot& buffer(double p) { _buffer = p; return *this; }
    Spot buffer(double p) const { return buffered(p); }
    Spot buffered(double p) const { Spot g(*this); g._buffer = p; return g; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::Spot;
}
