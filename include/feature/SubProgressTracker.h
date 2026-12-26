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

#include <cstddef>

namespace ai::tambo::tmodeler {

/** L'avancement d'une lecture, de 0 à 100, d'après la taille de ce qui est déjà lu ; il ne recule jamais. */
class SubProgressTracker {
public:
    explicit SubProgressTracker(std::size_t total) : total(total) {}
    const std::size_t total;
    /** Compte [inputSize] de plus et rend l'avancement. */
    int update(std::size_t inputSize);
    void reset() { _processed = 0; _last = 0; }

private:
    std::size_t _processed = 0;
    int _last = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::SubProgressTracker;
}
