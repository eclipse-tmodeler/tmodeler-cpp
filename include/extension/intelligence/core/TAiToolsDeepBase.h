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

#include <functional>
#include <optional>
#include <string>
#include "../../../core/JsonFwd.h"
#include "../../../field/media/utils/TFile.h"

namespace ai::tambo::tmodeler {

class TAiResult;
class TAiToolsConfig;

/** Ce que [TAiTools] met à la disposition de son moteur profond. */
class TAiToolsHost {
public:
    virtual ~TAiToolsHost() = default;
    virtual TAiToolsConfig& config() = 0;
    virtual void log(const std::string& message) = 0;
};

/** La partie profonde de [TAiTools] : passe l'appel au serveur TModeler, qui a les modèles. Inactive sans moteur. */
class TAiToolsDeepBase {
public:
    virtual ~TAiToolsDeepBase() = default;
    virtual bool available() const { return false; }
    /** Appelé une fois, avant tout autre appel. */
    virtual void attach(TAiToolsHost& /*host*/) {}
    /** Appelle cet outil du serveur ; [file] : le son ou l'image, pour les outils qui en prennent un. */
    virtual void call(const std::string& tool, const Json& args, const std::optional<TFile>& file, const std::function<void(const TAiResult&)>& result);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::TAiToolsDeepBase;
    using ::ai::tambo::tmodeler::TAiToolsHost;
}
