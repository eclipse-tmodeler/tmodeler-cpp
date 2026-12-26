/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Tob.h"

#include "core/Json.h"

namespace ai::tambo::tmodeler {

void Tob::read(const std::string& json, const std::function<void(const Json&)>& each) {
    const Json all = Json::parse(json, nullptr, false);
    if (all.is_array()) for (const Json& o : all) each(o);
}

void Tob::readRows(const std::string& json, std::size_t width, const std::function<void(const std::vector<const Json*>&)>& each) {
    const Json all = Json::parse(json, nullptr, false);
    if (all.is_array()) for (const Json& row : all) {
        if (!row.is_array() || row.size() != width) continue;
        std::vector<const Json*> parts;
        for (const Json& o : row) parts.push_back(&o);
        each(parts);
    }
}

} // namespace ai::tambo::tmodeler
