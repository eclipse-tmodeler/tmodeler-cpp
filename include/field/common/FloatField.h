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

#include "../base/TField.h"

namespace ai::tambo::tmodeler {

/** Un nombre à virgule : `FloatField total;`. */
class FloatField : public TField<FloatField, double> {
public:
    FloatField() : TField(TFtype::REAL) {}
    using TField::operator=;

    template <class V, std::enable_if_t<std::is_arithmetic_v<V>, int> = 0>
    Tany column(const V& v) const { return Tany(static_cast<double>(v)); }
    void setValue(Tany v) override;
    bool isNumeric() const override { return true; }

    FloatField& operator+=(double v) { set(get() + v); return *this; }
    FloatField& operator-=(double v) { set(get() - v); return *this; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::common {
    using ::ai::tambo::tmodeler::FloatField;
}
