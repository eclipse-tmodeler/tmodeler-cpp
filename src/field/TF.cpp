/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "field/base/TF.h"
#include "field/base/TFtype.h"

namespace ai::tambo::tmodeler {

std::string tf_str(TFtype type) {
    switch (type) {
        case TFtype::INTEGER: return "INTEGER";
        case TFtype::VARCHAR: return "VARCHAR";
        case TFtype::TEXT: return "TEXT";
        case TFtype::REAL: return "REAL";
        case TFtype::GEO: return "GEOMETRY";
        case TFtype::BLOB: return "BLOB";
    }
    return "";
}

std::string tf_str(TF value) {
    switch (value) {
        case TF::PRIMARY_KEY: return "PRIMARY KEY";
        case TF::AUTOINCREMENT: return "AUTOINCREMENT";
        case TF::NOT_NULL: return "NOT NULL";
        case TF::UNIQUE: return "UNIQUE";
        case TF::CHECK: return "CHECK";
        case TF::FOREIGN_KEY: return "FOREIGN KEY";
        case TF::DEFAULT: return "DEFAULT";
        case TF::INDEX: return "INDEX";
        case TF::CASCADE: return "CASCADE";
        case TF::SET_NULL: return "SET NULL";
        case TF::NO_ACTION: return "NO ACTION";
        case TF::RESTRICT: return "RESTRICT";
        case TF::SET_DEFAULT: return "SET DEFAULT";
        case TF::CURRENT_TIMESTAMP: return "CURRENT_TIMESTAMP";
        default: return "";
    }
}

std::string TFconstraints::toString() const {
    std::string r;
    for (unsigned i = 1; i <= static_cast<unsigned>(TF::DATE_TIME); i++) {
        const TF v = static_cast<TF>(i);
        if (has(v)) r += (r.empty() ? "" : ", ") + tf_str(v);
    }
    return r;
}

std::string TFconstraints::str() const {
    std::string r;
    for (TF v : { TF::PRIMARY_KEY, TF::AUTOINCREMENT, TF::NOT_NULL, TF::UNIQUE }) {
        if (has(v) && (v != TF::AUTOINCREMENT || isPrimaryKey())) r += (r.empty() ? "" : " ") + tf_str(v);
    }
    return r;
}

} // namespace ai::tambo::tmodeler
