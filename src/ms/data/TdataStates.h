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
#include "model/Tstate.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

/** Les états (`_state`) des objets d'un même enregistrement : créés ensemble, et récrits ensemble. */
class TdataStates {
public:
    explicit TdataStates(bool fromServer);
    ~TdataStates();
    TdataStates(const TdataStates&) = delete;
    TdataStates& operator=(const TdataStates&) = delete;

    /** Donne un état à chacun de ces objets neufs. */
    void create(const TmsGb::Items& items);
    /** Écrit ceux qui ont changé. */
    void flush();

    /** L'enregistrement en cours sur ce fil ; `nullptr` : aucun. */
    static TdataStates* open();
    /** Créé à l'instant, avec ses dates : il n'y a rien à récrire. */
    bool isFresh(const Tstate* state) const;
    void add(std::shared_ptr<Tstate> state) { _changed.push_back(std::move(state)); }

private:
    const bool _fromServer;
    TdataStates* const _before;
    std::vector<std::shared_ptr<Tstate>> _fresh, _changed;
};

} // namespace ai::tambo::tmodeler
