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

namespace ai::tambo::tmodeler {

/** Ce qu'un bloc de [TGate] fait dans sa base : lire (plusieurs ensemble), ou écrire (un seul à la fois). */
enum class RW { READ, WRITE };

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::RW;
}
