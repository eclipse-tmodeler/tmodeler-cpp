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

class TMProvider {
public:
    virtual ~TMProvider() = default;
    virtual void onServerStatusChange(bool isConnected) = 0;
    virtual void onCommit() = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::modeler {
    using ::ai::tambo::tmodeler::TMProvider;
}
