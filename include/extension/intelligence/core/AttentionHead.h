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

/** Une tête d'attention, pour les moteurs. */
class AttentionHead {
public:
    explicit AttentionHead(int dim) : dim(dim) {}
    const int dim;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::AttentionHead;
}
