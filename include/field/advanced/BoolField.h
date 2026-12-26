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

/** Oui ou non : `BoolField paid;`. La colonne garde 1 ou 0. */
class BoolField : public TField<BoolField, bool> {
public:
    BoolField() : TField(TFtype::INTEGER) {}
    using TField::operator=;

    template <class V, std::enable_if_t<std::is_arithmetic_v<V>, int> = 0>
    Tany column(const V& v) const { return Tany(static_cast<std::int64_t>(v ? 1 : 0)); }
    bool fromColumn(const Tany& cell) const;
    void setValue(Tany v) override;

    /** Vrai ; faux aussi quand la valeur est absente. */
    bool is() const { return get(); }
    BoolField& value(bool v) { set(v); return *this; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::BoolField;
}
