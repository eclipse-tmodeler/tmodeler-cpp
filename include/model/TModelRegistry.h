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
#include <vector>

namespace ai::tambo::tmodeler {

class Tclass;
class TmsCore;

/** Tous les modèles du programme, par le nom de leur table. Chacun s'y inscrit quand son `tms` est créé. */
class TModelRegistry {
public:
    /** Inscrit un modèle ; rend toujours vrai. Il n'est lu qu'au premier usage : rien ne se passe avant `main`. */
    static bool add(TmsCore& (*core)());
    /** Le modèle rangé dans cette table ; `nullptr` si l'application n'en a pas. */
    static const Tclass* classOf(const std::string& table);
    static TmsCore* coreOf(const std::string& table);
    static std::vector<const Tclass*> all();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TModelRegistry;
}
