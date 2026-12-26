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

#include <type_traits>
#include <utility>
#include "TGate.h"

namespace ai::tambo::tmodeler {

/** Travaille avec ce gestionnaire sur un fil de travail, seul dans sa base : `gated(Product::tms, [](auto& tms) { tms.save(p); });` */
template <class M, class F>
void gated(const M& tms, F&& block) {
    TGate::data(tms, [mine = tms, f = std::decay_t<F>(std::forward<F>(block))]() mutable { f(mine); });
}

/** Le même, tout de suite, et rend une valeur. */
template <class M, class F>
auto gatedResult(const M& tms, F&& block) {
    M mine = tms;
    return TGate::dataResult(tms, [&] { return block(mine); });
}

/** Le même ; [otherwise] en cas d'erreur. */
template <class M, class R, class F>
auto gatedResult(const M& tms, R otherwise, F&& block) {
    M mine = tms;
    return TGate::dataResult(std::move(otherwise), tms, [&] { return block(mine); });
}

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::gated;
    using ::ai::tambo::tmodeler::gatedResult;
}
