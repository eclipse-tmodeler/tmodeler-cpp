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

namespace ai::tambo::tmodeler {

/** Ce qu'il reste à faire après une écriture : dans la base (DIRECT), au serveur (SERVE), rien (NONE). */
enum class ProcessType { DIRECT, SERVE, NONE };

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::server {
    using ::ai::tambo::tmodeler::ProcessType;
}
