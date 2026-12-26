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

/** Des mots en vecteurs, pour les moteurs. */
class WordEmbeddings {
public:
    WordEmbeddings(int vocabSize, int dim) : vocabSize(vocabSize), dim(dim) {}
    const int vocabSize, dim;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::WordEmbeddings;
}
