/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "extension/synchronization/TSyncEngine.h"
#include "core/Log.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

void TSyncEngine::observe(const TmsGb& tms) { Log::d("🔄 Sync observation started for " + tms.name()); }

void TSyncEngine::listen(const TmsGb& tms) { Log::d("👂 Listening for server updates on " + tms.name()); }

} // namespace ai::tambo::tmodeler
