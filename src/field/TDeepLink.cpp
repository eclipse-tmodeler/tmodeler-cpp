/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "field/utils/TDeepLink.h"

#include <algorithm>
#include <atomic>

namespace ai::tambo::tmodeler {

namespace {

std::atomic<int> everywhere{ TDeepLink::UNLIMITED };
thread_local int level = 0;
thread_local int most = -1;                     // -1 : la limite de l'application

} // namespace

int TDeepLink::defaultDepth() { return everywhere; }
void TDeepLink::defaultDepth(int v) { everywhere = std::max(0, v); }
int TDeepLink::left() {
    const int limit = most < 0 ? everywhere.load(std::memory_order_relaxed) : most;
    return limit == UNLIMITED ? UNLIMITED : std::max(0, limit - level);
}
int TDeepLink::depth() { return level; }

TDeepLink::Step::Step() { level++; }
TDeepLink::Step::~Step() { level--; }
TDeepLink::Limit::Limit(int v) : before(most) { most = std::max(0, v); }
TDeepLink::Limit::~Limit() { most = before; }

} // namespace ai::tambo::tmodeler
