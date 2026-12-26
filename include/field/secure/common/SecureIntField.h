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

#include "../../common/IntField.h"
#include "SecureField.h"

namespace ai::tambo::tmodeler {

/** Raccourci de `IntField().secure(scheme)` : un nombre entier, rangé chiffré. */
using SecureIntField = TSecureField<IntField>;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::secure::common {
    using ::ai::tambo::tmodeler::SecureIntField;
}
