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

#include "../core/Tany.h"

namespace ai::tambo::tmodeler {

class TmsGb;

/** Un flux ([TFlow]) sans le type de ses objets : ce que la synchronisation y règle quand la réponse du serveur arrive. */
class TFlowGb {
public:
    virtual ~TFlowGb() = default;
    virtual const TmsGb& model() const = 0;
    virtual int bufferSize() const = 0;
    virtual void availableCount(int v) = 0;
    virtual int availableCount() const = 0;
    /** Ne charge que ces objets, par leur clé locale ; une liste vide : aucun. */
    virtual void only(const KeysType& keys) = 0;
    virtual void deepLinkResolve(bool enabled) = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::TFlowGb;
}
