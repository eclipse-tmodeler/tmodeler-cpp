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

namespace ai::tambo::tmodeler {

/** La réponse d'une requête écrite à la main (`X::tms.query("SELECT …")`). */
class TqResult {
public:
    enum class TStatus { DONE, NOT_FOUND };
    TStatus status = TStatus::DONE;
    std::string data;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::result {
    using ::ai::tambo::tmodeler::TqResult;
}
