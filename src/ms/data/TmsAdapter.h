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

#include <memory>
#include <vector>
#include "db/Ttable.h"
#include "db/TtableField.h"

namespace ai::tambo::tmodeler {

class TBaseModel;
class Tdb;
class TmsCore;
class Trow;

/** La table d'un modèle, telle que sa classe la décrit. */
struct TmsAdapter {
    /** Fait créer ou contrôler la table par cette base ; ne fait rien si c'est déjà fait. */
    static bool prepare(TmsCore& core, Tdb& db);
    static std::vector<TtableField> columns(const Tclass& c);
    static std::shared_ptr<const Tcontent> content(const Tclass& c);
    /**
     * Remplit [item] avec les colonnes d'une ligne, à partir de [at], et rend la suivante ; sans vis-à-vis (`LEFT JOIN`), il reste
     * vide, et marqué. [linked], [left] : faut-il suivre ses liens, et sur combien de niveaux.
     */
    static int load(const Trow& row, int at, TBaseModel& item, bool linked, int left);
};

} // namespace ai::tambo::tmodeler
