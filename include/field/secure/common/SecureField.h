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

#include <type_traits>

#include "../../../security/TSecure.h"

namespace ai::tambo::tmodeler {

/** Le même champ que [F], chiffré d'avance : ses valeurs s'écrivent et se lisent comme d'habitude, la colonne ne contient que le chiffré. */
template <class F>
class TSecureField : public F {
public:
    TSecureField() : TSecureField(TSymmetric()) {}
    template <class S, class = std::enable_if_t<std::is_base_of_v<TSecure, S>>>
    explicit TSecureField(const S& scheme) { this->secure(scheme); }
    /** Pour `SecureTextField().notNull()`, qui est un `TextField`. */
    TSecureField(const F& field) : F(field) {}
    using F::operator=;
};

} // namespace ai::tambo::tmodeler
