/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "model/TmEventBus.h"
#include "db/Tdb.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

void TmEventBus::publish(TBaseModel& item) {
    const TmsGb& tms = item.manager();
    if (!tms.ready()) return;
    if (const auto table = tms.db()->table(tms.name())) table->notifyEmit(item);
}

} // namespace ai::tambo::tmodeler
