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

namespace ai::tambo::tmodeler {

/** Comment une forme se dessine sur une carte. */
struct DrawingStyle {
    int fillColor = 0xFFFFFF;       // blanc
    int borderColor = 0x000000;     // noir
    int borderWidth = 1;
    int zIndex = 0;
    bool visible = true;
    bool selected = false;
    bool oneWay = false;

    DrawingStyle() = default;
    DrawingStyle(int fill, int border, int width = 1, int z = 0) : fillColor(fill), borderColor(border), borderWidth(width), zIndex(z) {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils::geometry {
    using ::ai::tambo::tmodeler::DrawingStyle;
}
