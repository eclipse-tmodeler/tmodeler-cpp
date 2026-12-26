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

#include "TNodeToken.h"

namespace ai::tambo::tmodeler {

/** Un modèle qui est aussi un nœud du graphe de sécurité : il porte son jeton. */
template <class T>
class TNode : public TModel<T> {
    TM_SCHEMA_BASE(&(TModel<T>::clazz()), TNode, "", TF(token))

    ModelField<TNodeToken> token;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::security::core {
    using ::ai::tambo::tmodeler::TNode;
}
