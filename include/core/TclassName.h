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

#include <string>
#include <typeinfo>

namespace ai::tambo::tmodeler {

/** Le nom complet d'un type C++, lisible sur tous les compilateurs : `shop::Order`. */
std::string classQualifiedName(const std::type_info& type);

/** Le nom seul : `Order`. */
std::string className(const std::type_info& type);

} // namespace ai::tambo::tmodeler
