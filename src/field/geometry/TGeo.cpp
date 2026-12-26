/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/utils/geometry/TGeo.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

#include "core/Tany.h"
#include "field/utils/geometry/Geometry.h"

namespace ai::tambo::tmodeler {

TGeo::TGeo() = default;
TGeo::TGeo(Type t) : type(t) {}
TGeo::TGeo(const TGeo& o) = default;
TGeo::TGeo(TGeo&& o) noexcept = default;
TGeo& TGeo::operator=(const TGeo& o) = default;
TGeo& TGeo::operator=(TGeo&& o) noexcept = default;
TGeo::~TGeo() = default;

void TGeo::add(const Spot& s) { spots.push_back(s); }

bool TGeo::isNull() const {
    if (isMultiPolygon()) return polygons.empty();
    if (!spots.empty()) return false;
    const auto* s = dynamic_cast<const Spot*>(this);
    return !s || (s->x == 0 && s->y == 0);
}

bool TGeo::isRect() const {
    if (spots.size() != 5 || spots[0] != spots[4]) return false;
    for (std::size_t i = 0; i < 4; i++) if (spots[i].x != spots[i + 1].x && spots[i].y != spots[i + 1].y) return false;
    return true;
}

Rect TGeo::bound() const {
    double x0 = std::numeric_limits<double>::max(), y0 = x0, x1 = -x0, y1 = -x0;
    const auto see = [&](const std::vector<Spot>& all) {
        for (const Spot& s : all) {
            x0 = std::min(x0, s.x);
            x1 = std::max(x1, s.x);
            y0 = std::min(y0, s.y);
            y1 = std::max(y1, s.y);
        }
    };
    if (isSpot()) see({ asSpot() });
    else if (isMultiPolygon()) for (const Polygon& p : polygons) see(p.spots);
    else see(spots);
    if (x0 > x1) throw std::logic_error("Cannot compute bound of empty location");
    return { Spot(x0, y0), Spot(x1, y0), Spot(x1, y1), Spot(x0, y1) };
}

// ---------------------------------------------------------------- sous sa classe

Spot TGeo::asSpot() const {
    if (const auto* s = dynamic_cast<const Spot*>(this)) return *s;
    if (!isSpot() || spots.empty()) throw std::logic_error("TGeo: not a Spot");
    return spots[0];
}

Line TGeo::asLine() const {
    if (!isLine()) throw std::logic_error("TGeo: not a Line");
    return Line(spots);
}

Polygon TGeo::asPolygon() const {
    if (!isPolygon()) throw std::logic_error("TGeo: not a Polygon");
    Polygon p;
    p.spots = spots;
    return p;
}

Rect TGeo::asRect() const {
    if (!isRect()) throw std::logic_error("TGeo: not a Rect");
    return { spots[0], spots[1], spots[2], spots[3] };
}

MultiPolygon TGeo::asMultiPolygon() const {
    if (!isMultiPolygon()) throw std::logic_error("TGeo: not a MultiPolygon");
    MultiPolygon m;
    m.polygons = polygons;
    return m;
}

// ---------------------------------------------------------------- son texte

namespace {

std::string pointText(const Spot& s) { return numberText(s.x) + " " + numberText(s.y); }

std::string pointsText(const std::vector<Spot>& all) {
    std::string r;
    for (const Spot& s : all) r += (r.empty() ? "" : ", ") + pointText(s);
    return r;
}

std::string ringText(const std::vector<Spot>& all) {
    if (all.size() < 3 || all.front() != all.back()) throw std::logic_error("TPolygon must be closed");
    return "((" + pointsText(all) + "))";
}

/** Ce qu'il y a dans [s] après [open], et avant [close] ; [last] : le dernier [close]. Rien s'ils n'y sont pas. */
std::string between(const std::string& s, const std::string& open, const std::string& close, bool last = false) {
    const std::size_t from = s.find(open);
    if (from == std::string::npos) return "";
    const std::size_t at = from + open.size(), to = last ? s.rfind(close) : s.find(close, at);
    return to == std::string::npos || to < at ? s.substr(at) : s.substr(at, to - at);
}

} // namespace

std::string TGeo::toString() const {
    std::string s;
    switch (type) {
        case Type::Spot: s = "POINT(" + pointText(asSpot()) + ")"; break;
        case Type::Line: s = "LINESTRING(" + pointsText(spots) + ")"; break;
        case Type::Polygon: s = "POLYGON" + ringText(spots); break;
        case Type::MultiPolygon:
            for (const Polygon& p : polygons) s += (s.empty() ? "" : ", ") + ringText(p.spots);
            s = "MULTIPOLYGON(" + s + ")";
            break;
    }
    return _buffer != 0 ? "ST_Buffer(" + filterFunction + "('" + s + "', " + std::to_string(srid) + "), " + numberText(_buffer) + ")" : s;
}

TGeo TGeo::fromString(const std::string& text) {
    const auto wrong = [&]() -> std::invalid_argument { return std::invalid_argument("Unsupported or malformed geometry string: " + text); };
    const auto spot = [&](const std::string& token) {
        std::vector<double> xy;
        for (std::size_t at = 0; at < token.size();) {
            const std::size_t from = token.find_first_not_of(" \t\r\n", at);
            if (from == std::string::npos) break;
            at = std::min(token.find_first_of(" \t\r\n", from), token.size());
            const Tany v = asNumber(Tany(token.substr(from, at - from)));
            if (const auto* i = std::get_if<std::int64_t>(&v)) xy.push_back(static_cast<double>(*i));
            else if (const auto* d = std::get_if<double>(&v)) xy.push_back(*d);
            else throw wrong();
        }
        if (xy.size() < 2) throw wrong();
        return Spot(xy[0], xy[1]);
    };
    const auto points = [&](const std::string& coords) {
        std::vector<Spot> all;
        for (std::size_t at = 0; at <= coords.size();) {
            const std::size_t to = std::min(coords.find(',', at), coords.size());
            all.push_back(spot(coords.substr(at, to - at)));
            at = to + 1;
        }
        return all;
    };
    const auto is = [&](const char* start) { return text.rfind(start, 0) == 0; };
    if (is("POINT(")) {
        TGeo g(Type::Spot);
        g.spots.push_back(spot(between(text, "(", ")")));
        return g;
    }
    if (is("LINESTRING(")) {
        TGeo g(Type::Line);
        g.spots = points(between(text, "(", ")"));
        return g;
    }
    if (is("POLYGON((")) {
        TGeo g(Type::Polygon);
        g.spots = points(between(text, "((", "))"));
        return g;
    }
    if (is("MULTIPOLYGON(")) {
        TGeo g(Type::MultiPolygon);
        std::string rest = between(text, "(", ")", true);
        while (rest.find("((") != std::string::npos) {
            Polygon p;
            p.spots = points(between(rest, "((", "))"));
            g.polygons.push_back(std::move(p));
            const std::size_t end = rest.find("))");
            rest = end == std::string::npos ? "" : rest.substr(end + 2);
        }
        return g;
    }
    throw wrong();
}

// ---------------------------------------------------------------- point, ligne, polygone, rectangle

Spot::Spot(double _x, double _y) : TGeo(Type::Spot), x(_x), y(_y) {
    const Spot me(*this);
    spots.push_back(me);
}

Spot Spot::projection(const Spot& a, const Spot& b) const {
    const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
    if (len2 == 0) return a;
    const double t = std::max(0.0, std::min(1.0, ((x - a.x) * dx + (y - a.y) * dy) / len2));
    return { a.x + t * dx, a.y + t * dy };
}

double Spot::distance(const Spot& other) const {
    const double dx = x - other.x, dy = y - other.y;
    return std::sqrt(dx * dx + dy * dy);
}

double Line::length() const {
    double total = 0;
    for (std::size_t i = 1; i < spots.size(); i++) total += spots[i].distance(spots[i - 1]);
    return total;
}

namespace {

/** Le point de [line] le plus proche de [p], et le segment où il est. */
std::pair<Spot, std::size_t> nearest(const std::vector<Spot>& line, const Spot& p) {
    double least = std::numeric_limits<double>::max();
    std::pair<Spot, std::size_t> r;
    for (std::size_t i = 0; i + 1 < line.size(); i++) {
        const Spot at = p.projection(line[i], line[i + 1]);
        const double d = at.distance(p);
        if (d < least) { least = d; r = { at, i }; }
    }
    return r;
}

} // namespace

Spot Line::projection(const Spot& p) const { return nearest(spots, p).first; }

Line Line::sub(const Spot& s1, const Spot& s2) const {
    if (spots.empty()) return {};
    auto a = nearest(spots, s1), b = nearest(spots, s2);
    const Spot& start = spots[a.second];
    const bool reversed = b.second < a.second || (a.second == b.second && b.first.distance(start) < a.first.distance(start));
    if (reversed) std::swap(a, b);
    std::vector<Spot> r = { a.first };
    r.insert(r.end(), spots.begin() + static_cast<std::ptrdiff_t>(a.second) + 1, spots.begin() + static_cast<std::ptrdiff_t>(b.second) + 1);
    if (r.size() > 1) r.back() = b.first;
    else r.push_back(b.first);
    if (reversed) std::reverse(r.begin(), r.end());
    return Line(r);
}

void Polygon::close() {
    if (size() >= 3 && first() != last()) spots.push_back(Spot(spots[0]));
}

void Polygon::validate() const {
    if (!isClosed()) throw std::logic_error("TPolygon must be closed");
}

Rect::Rect(const Spot& a, const Spot& b, const Spot& c, const Spot& d) {
    add(a, b, c, d, a);
    for (std::size_t i = 0; i < 4; i++)
        if (spots[i].x != spots[i + 1].x && spots[i].y != spots[i + 1].y) throw std::logic_error("Two consecutive points are not axis-aligned");
}

double Rect::xmin() const { return std::min({ get(0).x, get(1).x, get(2).x, get(3).x }); }
double Rect::xmax() const { return std::max({ get(0).x, get(1).x, get(2).x, get(3).x }); }
double Rect::ymin() const { return std::min({ get(0).y, get(1).y, get(2).y, get(3).y }); }
double Rect::ymax() const { return std::max({ get(0).y, get(1).y, get(2).y, get(3).y }); }

bool Rect::cross(const TGeo& l) const {
    const Rect r = l.bound();
    return !(r.xmax() < xmin() || r.xmin() > xmax()) && !(r.ymax() < ymin() || r.ymin() > ymax());
}

bool Rect::contains(const TGeo& l) const {
    const Rect r = l.bound();
    return r.xmin() >= xmin() && r.xmax() <= xmax() && r.ymin() >= ymin() && r.ymax() <= ymax();
}

double Rect::area() const { return std::abs(get(2).x - get(0).x) * std::abs(get(2).y - get(0).y); }

} // namespace ai::tambo::tmodeler
