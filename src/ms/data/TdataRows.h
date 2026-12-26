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
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

/** Les objets, devenus des lignes. Chaque fonction rend le nombre d'objets écrits ; 0 : la base a refusé. */
struct TdataRows {
    /** Clés réunies dans une même requête. */
    static constexpr std::size_t PACK = 400;

    /** Toutes les colonnes ; une valeur que l'objet ne donne pas prend la valeur par défaut du modèle. Chaque objet reçoit sa clé. */
    static int create(const TmsGb& tms, const TmsGb::Items& items);
    /** Les valeurs que l'objet donne, et celles qu'on a vidées exprès ; les autres colonnes restent comme elles sont. */
    static int update(const TmsGb& tms, const TmsGb::Items& items);
    static bool erase(Tdb& db, const std::string& table, const KeysType& keys);
    /**
     * L'état local (`_state`) d'une ligne supprimée part avec elle. Seul un lien local (négatif) est suivi : un état venu du serveur
     * n'est jamais touché. Un état introuvable ne fait jamais échouer la suppression de la ligne.
     */
    static void eraseStates(const std::vector<std::int64_t>& links);
    /** `3, 4, 5` : les clés, à partir de [from], [PACK] au plus. */
    static std::string list(const KeysType& keys, std::size_t from);
};

} // namespace ai::tambo::tmodeler
