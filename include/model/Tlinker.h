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

#include "../field/common/IntField.h"
#include "../field/common/TextField.h"
#include "TModel0.h"

namespace ai::tambo::tmodeler {

/** Qui cite un objet : le modèle, le champ, et la clé locale de celui qui le cite. */
class Tlinker : public TModel0<Tlinker> {
    TM_SCHEMA_EXPLICIT(TMSuper(TModel0), Tlinker, "ai.tambo.tmodeler.model", TF(model), TF(field), TF(fk))
    /** Le nom de sa table. */
    TextField model;
    TextField field;
    IntField fk = IntField().indexed();

    /** L'objet qui cite, lu dans la base ; `nullptr` s'il n'y est plus. */
    std::shared_ptr<TBaseModel> item() const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::Tlinker;
}
