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

/** Ce qu'une fusion garde : les lignes qui ont un vis-à-vis (INNER), ou toutes celles de la première table (LEFT)… */
enum class JoinType { INNER, LEFT, RIGHT, FULL, CROSS, SELF };

/** Le mot SQL. Une table fusionnée avec elle-même garde toutes ses lignes : `LEFT`. */
inline const char* joinToString(JoinType type) {
    switch (type) {
        case JoinType::LEFT: case JoinType::SELF: return "LEFT";
        case JoinType::RIGHT: return "RIGHT";
        case JoinType::FULL: return "FULL";
        case JoinType::CROSS: return "CROSS";
        default: return "INNER";
    }
}

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::filter {
    using ::ai::tambo::tmodeler::JoinType;
}
