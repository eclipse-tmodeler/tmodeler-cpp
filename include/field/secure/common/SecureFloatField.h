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

#include "../../common/FloatField.h"
#include "SecureField.h"

namespace ai::tambo::tmodeler {

/** Raccourci de `FloatField().secure(scheme)` : un nombre à virgule, rangé chiffré. */
using SecureFloatField = TSecureField<FloatField>;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::secure::common {
    using ::ai::tambo::tmodeler::SecureFloatField;
}
