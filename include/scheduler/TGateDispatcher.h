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

#include <functional>

namespace ai::tambo::tmodeler {

/** Les fils de travail de [TGate] : créés au besoin, 64 au plus, rendus quand ils ne servent plus. */
class TGateDispatcher {
public:
    static void io(std::function<void()> task);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::TGateDispatcher;
}
