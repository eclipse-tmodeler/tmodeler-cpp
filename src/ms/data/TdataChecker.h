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

#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

/**
 * Le contrôle fait avant d'écrire : valeurs obligatoires (`notNull`), règles (`check`), valeurs uniques (`unique`).
 * Il juge ce que la ligne va contenir, défauts du modèle compris ; il est le même partout, et son message nomme tout.
 */
struct TdataChecker {
    /**
     * Ceux de [items] qu'on peut écrire.
     * - Venus de l'application : tous, ou aucun, et [TdbRefused] dit chaque raison.
     * - Venus du serveur : une règle violée est seulement notée ; une ligne que la base refuserait est laissée, les autres sont gardées.
     */
    static TmsGb::Items check(const TmsGb& tms, const TmsGb::Items& items, bool fromServer);
};

} // namespace ai::tambo::tmodeler
