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

#include "Spot.h"

namespace ai::tambo::tmodeler {

/** Une ligne, point après point : `Line(Spot(0, 0), Spot(0, 5), Spot(5, 5))`. */
class Line : public TGeo {
public:
    Line() : TGeo(Type::Line) {}
    template <class... Spots>
    Line(const Spot& first, const Spots&... rest) : Line() { add(first, rest...); }
    Line(const std::vector<Spot>& pts) : Line() { spots = pts; }

    template <class... Spots>
    void add(const Spot& first, const Spots&... rest) { spots.push_back(first); (spots.push_back(rest), ...); }
    void add(int index, const Spot& s) { spots.insert(spots.begin() + index, s); }
    void set(int index, const Spot& s) { spots.at(static_cast<std::size_t>(index)) = s; }
    const Spot& get(int index) const { return spots.at(static_cast<std::size_t>(index)); }
    Spot& get(int index) { return spots.at(static_cast<std::size_t>(index)); }
    const Spot& first() const { return spots.at(0); }
    Spot& first() { return spots.at(0); }
    const Spot& last() const { return get(size() - 1); }
    Spot& last() { return get(size() - 1); }
    void remove(int index) { spots.erase(spots.begin() + index); }
    int size() const { return static_cast<int>(spots.size()); }
    bool isEmpty() const { return spots.empty(); }
    bool empty() const { return spots.empty(); }
    void clear() { spots.clear(); }
    const std::vector<Spot>& all() const { return spots; }

    double length() const;
    /** Le point de la ligne le plus proche de [p]. */
    Spot projection(const Spot& p) const;
    double distance(const Spot& spot) const { return spot.distance(projection(spot)); }
    /** Le morceau de la ligne entre [s1] et [s2], ramenés chacun à son point le plus proche ; dans le sens de [s1] vers [s2]. */
    Line sub(const Spot& s1, const Spot& s2) const;

    Line clone() const { return *this; }
    Line& buffer(double p) { _buffer = p; return *this; }
    Line buffer(double p) const { return buffered(p); }
    Line buffered(double p) const { Line g(*this); g._buffer = p; return g; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::Line;
}
