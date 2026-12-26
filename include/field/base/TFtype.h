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

#include <string>

namespace ai::tambo::tmodeler {

/** Le type d'une colonne. */
enum class TFtype { INTEGER, VARCHAR, TEXT, REAL, GEO, BLOB };

std::string tf_str(TFtype type);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::base {
    using ::ai::tambo::tmodeler::TFtype;
}
