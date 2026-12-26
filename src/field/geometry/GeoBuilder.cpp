/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/utils/geometry/GeoBuilder.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace ai::tambo::tmodeler {

namespace {

/** Ce qui est au bout de ce chemin (`geometry.coordinates`) ; `nullptr` si on n'y arrive pas. */
const Json* byPath(const Json& root, const std::string& path) {
    const Json* at = &root;
    for (std::size_t from = 0; from <= path.size();) {
        const std::size_t to = std::min(path.find('.', from), path.size());
        if (!at->is_object()) return nullptr;
        const auto it = at->find(path.substr(from, to - from));
        if (it == at->end()) return nullptr;
        at = &*it;
        from = to + 1;
    }
    return at;
}

struct Reader {
    bool close;
    /** Les coordonnées ne sont pas écrites dans le même ordre des deux côtés. */
    bool swapped;

    Spot spot(const Json& at) const {
        const double a = at.at(0).get<double>(), b = at.at(1).get<double>();
        return swapped ? Spot(b, a) : Spot(a, b);
    }
    std::vector<Spot> spots(const Json& at) const {
        if (!at.is_array()) throw std::invalid_argument("Coordinates are not a list");
        std::vector<Spot> all;
        for (const Json& s : at) all.push_back(spot(s));
        return all;
    }
    Polygon polygon(const Json& at) const {
        Polygon p;
        p.spots = spots(at.at(0));                          // le premier anneau : le contour
        if (close) p.close();
        return p;
    }
};

} // namespace

TGeo GeoBuilder::build(const std::string& data, const std::string& typePath, const std::string& coordsPath, bool autoClose,
    CoordOrder systemCoordOrder, CoordOrder dataCoordOrder, std::optional<TGeo::Type> geoType) const {
    static const char* names[] = { "POINT", "LINESTRING", "POLYGON", "MULTIPOLYGON" };
    const Json root = Json::parse(data, nullptr, false);
    if (root.is_discarded()) return TGeo::fromString(data);
    std::string type = geoType ? names[static_cast<int>(*geoType)] : "";
    const Json* coords = &root;
    if (!coordsPath.empty()) {
        if (type.empty()) {
            const Json* t = byPath(root, typePath);
            if (!t || !t->is_string()) throw std::invalid_argument("Geometry type not found at path: " + typePath);
            type = t->get<std::string>();
        }
        coords = byPath(root, coordsPath);
        if (!coords) throw std::invalid_argument("Coordinates not found at path: " + coordsPath);
    }
    else if (type.empty()) type = "POLYGON";
    std::transform(type.begin(), type.end(), type.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

    const Reader read{ autoClose, systemCoordOrder != dataCoordOrder };
    if (type == "POINT") return read.spot(*coords);
    if (type == "LINESTRING") return Line(read.spots(*coords));
    if (type == "POLYGON") return read.polygon(*coords);
    if (type == "MULTIPOLYGON") {
        MultiPolygon m;
        for (const Json& p : *coords) m.add(read.polygon(p));
        return m;
    }
    throw std::invalid_argument("Unsupported geometry type: " + type);
}

TGeo GeoBuilder::build(const TFile& data, const std::string& typePath, const std::string& coordsPath, bool autoClose, CoordOrder systemCoordOrder, CoordOrder dataCoordOrder) const {
    return build(data.readText(), typePath, coordsPath, autoClose, systemCoordOrder, dataCoordOrder);
}

} // namespace ai::tambo::tmodeler
