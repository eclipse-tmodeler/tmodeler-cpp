/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "model/Tlinker.h"
#include "model/TModelRegistry.h"

namespace ai::tambo::tmodeler {

TM_MANAGER(Tlinker)

std::shared_ptr<TBaseModel> Tlinker::item() const {
    const Tclass* c = TModelRegistry::classOf(model.get());
    return c && c->manager() ? c->manager()->oneByKey(fk.get()) : nullptr;
}

} // namespace ai::tambo::tmodeler
