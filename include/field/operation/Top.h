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

/** Tout ce qu'une condition, un tri ou un calcul peut demander. */
enum class Top {
    NONE,
    GreaterThan,
    LessThan,
    Equal,
    NotEqual,
    In,
    Like,
    GreaterThanEqual,
    LessThanEqual,
    Between,
    IsNull,
    And,
    Or,
    Not,
    Asc,
    Desc,
    GroupBy,
    Max,
    Min,
    Avg,
    Sum,
    Count,
    CountDistinct,
    ST_Equals,
    ST_Intersects,
    ST_Contains,
    ST_Within,
    ST_Touches,
    ST_Crosses,
    ST_Overlaps,
    ST_Disjoint,
    MbrIntersects,
    ST_Buffer,
    ST_Intersection,
    ST_DWithin,
    ST_Distance,
    ST_Area,
    ST_Length,
    ST_Perimeter,
    ST_Azimuth,
    ST_X,
    ST_Y,
    ST_NumPoints,
    ST_Dimension,
    ST_GeometryType,
    ST_IsClosed
};

/** Son nom avant l'alignement sur Kotlin. */
using Operator = Top;

/** Le mot SQL : `>`, `LIKE`, ` AND `, `SUM`, `ST_Distance`… */
const char* opToString(Top op);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::operation {
    using ::ai::tambo::tmodeler::Operator;
    using ::ai::tambo::tmodeler::Top;
}
