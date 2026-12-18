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

#include "model/TModel.hpp"

namespace ai::tambo::tmodeler {

template <typename... Ts>
class TVirtualModel {

};

} // namespace ai::tambo::tmodeler

// Packages alignés sur TModeler Kotlin (ai.tambo.tmodeler.*) : même chemin qu'en Kotlin, ex. ai::tambo::tmodeler::model::TVirtualModel
namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TVirtualModel;
}
