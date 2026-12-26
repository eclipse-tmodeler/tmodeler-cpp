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

#include <field/advanced/GeoField.h>
#include <model/TModel.h>

/** Des modèles avec une position ou une forme. */
namespace samples {

using namespace ai::tambo::tmodeler;

class City : public TModel<City> {
    TM_SCHEMA(City, "ai.tambo.tmodeler.appsample.places", TF(name))
    TextField name;
};

class Stop : public TModel<Stop> {
    TM_SCHEMA(Stop, "ai.tambo.tmodeler.appsample.places", TF(name), TF(city), TF(position))
    TextField name;
    ModelField<City> city;
    GeoField position;
};

/** Un quartier : son contour, sa rue principale, son point central. */
class District : public TModel<District> {
    TM_SCHEMA(District, "ai.tambo.tmodeler.appsample.maps", TF(name), TF(zone), TF(road), TF(center))
    TextField name;
    GeoField zone = GeoField().type(GeoField::POLYGON);
    GeoField road = GeoField().type(GeoField::LINESTRING);
    GeoField center = GeoField().type(GeoField::POINT);
};

} // namespace samples
