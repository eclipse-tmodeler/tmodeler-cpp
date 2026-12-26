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

/** Un nombre entier, jusqu'à 9 milliards de milliards : `IntField age;`. */
class IntField : public TField<IntField, std::int64_t> {
public:
    IntField() : TField(TFtype::INTEGER) {}
    using TField::operator=;

    /** `age > 2.5` garde sa virgule ; rangée dans le champ, elle tombe. */
    template <class V, std::enable_if_t<std::is_arithmetic_v<V> || std::is_enum_v<V>, int> = 0>
    Tany column(const V& v) const { return cell(v); }
    void setValue(Tany v) override;
    bool isNumeric() const override { return true; }

    IntField& operator+=(std::int64_t v) { set(get() + v); return *this; }
    IntField& operator-=(std::int64_t v) { set(get() - v); return *this; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::common {
    using ::ai::tambo::tmodeler::IntField;
}
