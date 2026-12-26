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

class Tclass;
class Tserial;

/** Ce que tout objet de TModeler sait dire de lui-même : sa classe, et comment il s'écrit en JSON. */
class Treflexion {
public:
    virtual ~Treflexion() = default;
    virtual Tserial& serial() = 0;
    virtual Tclass& clazz() = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Treflexion;
}
