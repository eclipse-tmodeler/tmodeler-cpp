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

#include <optional>
#include <string>

#include "../../../core/Json.h"
#include "../../media/utils/TFile.h"
#include "MultiPolygon.h"

namespace ai::tambo::tmodeler {

/** Dans quel ordre s'écrivent les deux nombres d'un point : latitude puis longitude, ou l'inverse. */
enum class CoordOrder { LAT_LON, LON_LAT };

/** Une forme à partir d'un texte GeoJSON (ou WKT) : `GeoBuilder().build(texte)`. */
class GeoBuilder {
public:
    /**
     * [typePath] et [coordsPath] : où lire le type et les coordonnées ; [coordsPath] vide : le texte entier est les coordonnées,
     * d'un polygone si [geoType] ne dit rien. [autoClose] ferme les polygones ouverts.
     */
    TGeo build(const std::string& data, const std::string& typePath = "geometry.type", const std::string& coordsPath = "geometry.coordinates", bool autoClose = true,
        CoordOrder systemCoordOrder = CoordOrder::LON_LAT, CoordOrder dataCoordOrder = CoordOrder::LON_LAT, std::optional<TGeo::Type> geoType = std::nullopt) const;
    TGeo build(const TFile& data, const std::string& typePath = "geometry.type", const std::string& coordsPath = "geometry.coordinates", bool autoClose = true,
        CoordOrder systemCoordOrder = CoordOrder::LON_LAT, CoordOrder dataCoordOrder = CoordOrder::LON_LAT) const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::CoordOrder;
    using ::ai::tambo::tmodeler::GeoBuilder;
}
