/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "field/common/FloatField.h"
#include "field/common/IntField.h"
#include "field/common/TextField.h"

namespace ai::tambo::tmodeler {

namespace {

/** Un nombre, ou rien : un texte qui n'est pas un nombre n'a pas sa place dans une colonne de nombres. */
Tany number(const Tany& v) {
    Tany n = asNumber(v);
    return std::holds_alternative<std::string>(n) ? Tany() : n;
}

} // namespace

void IntField::setValue(Tany v) {
    if (!isSecure() && !std::holds_alternative<std::int64_t>(v)) {
        v = number(v);
        if (const double* d = std::get_if<double>(&v)) v = static_cast<std::int64_t>(*d);
    }
    _value = std::move(v);
}

void FloatField::setValue(Tany v) {
    if (!isSecure() && !std::holds_alternative<double>(v)) {
        v = number(v);
        if (const std::int64_t* i = std::get_if<std::int64_t>(&v)) v = static_cast<double>(*i);
    }
    _value = std::move(v);
}

void TextField::setValue(Tany v) {
    if (!absent(v) && !std::holds_alternative<std::string>(v)) v = cellText(v);
    _value = std::move(v);
}

} // namespace ai::tambo::tmodeler
