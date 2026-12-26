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

#include "../../../field/advanced/JsonField.h"
#include "../../../field/advanced/ModelField.h"
#include "../../../field/advanced/TimeField.h"
#include "../../../model/TModel.h"

namespace ai::tambo::tmodeler {

/** Le jeton d'un nœud : ses clés, leur durée, et le jeton qu'il remplace. */
class TNodeToken : public TModel<TNodeToken> {
    TM_SCHEMA_BASE(TModelSuper, TNodeToken, "", TF(public_k), TF(private_k), TF(from), TF(to), TF(parent))

    JsonField public_k, private_k;
    TimeField from, to;
    ModelField<TNodeToken> parent;

    TNodeToken& generate(const TNodeToken* /*parent*/) { return *this; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::security::core {
    using ::ai::tambo::tmodeler::TNodeToken;
}
