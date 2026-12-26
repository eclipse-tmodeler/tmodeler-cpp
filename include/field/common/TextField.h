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

#include <string_view>

#include "../base/TField.h"

namespace ai::tambo::tmodeler {

/** Un texte : `TextField name;`. Avec une longueur au plus : `TextField name = TextField().len(30);`. */
class TextField : public TField<TextField, std::string> {
public:
    TextField() : TField(TFtype::TEXT) {}
    using TField::operator=;

    Tany column(const std::string& v) const { return Tany(v); }
    Tany column(const char* v) const { return v ? Tany(std::string(v)) : Tany(); }
    Tany column(std::string_view v) const { return Tany(std::string(v)); }
    void setValue(Tany v) override;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::common {
    using ::ai::tambo::tmodeler::TextField;
}
