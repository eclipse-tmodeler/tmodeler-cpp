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

#include <nlohmann/json_fwd.hpp>

namespace ai::tambo::tmodeler {

/** Garde les clés dans l'ordre où elles sont écrites, comme Kotlin. Déclaration seule : `core/Json.h` donne tout le reste. */
using Json = nlohmann::ordered_json;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Json;
}
