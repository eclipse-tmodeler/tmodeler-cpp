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

/** Comment le serveur rend la réponse d'une fonctionnalité. */
enum class ResponseMode {
    /** Il l'écrit dans un fichier que l'application télécharge (un second aller-retour). */
    FILE,
    /** Dans la réponse elle-même : à préférer quand elle est petite. */
    TEXT,
    /** Il choisit : dans la réponse si elle est petite, sinon un fichier. */
    AUTO
};

/** Ce qui part dans le paramètre `t_response` : `file`, `text` ou `auto`. */
std::string wire(ResponseMode mode);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::ResponseMode;
    using ::ai::tambo::tmodeler::wire;
}
