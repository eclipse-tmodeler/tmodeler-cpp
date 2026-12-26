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
#include <string>
#include <vector>
#include "../../../field/media/utils/TFile.h"
#include "../../../intelligence/agent/TAgentConfig.h"

namespace ai::tambo::tmodeler {

class TAssistantConfig;
struct TAssistantReply;

/** Ce que [TAssistant] met à la disposition de son moteur profond. */
class TAssistantHost {
public:
    virtual ~TAssistantHost() = default;
    virtual TAssistantConfig& config() = 0;
    virtual void log(const std::string& message) = 0;
};

/** La partie profonde de [TAssistant] : le personnage (son identité, sa consigne, sa voix), qui agit par [TAgent]. Inactive sans moteur. */
class TAssistantDeepBase {
public:
    using Reply = std::function<void(const TAssistantReply&)>;
    virtual ~TAssistantDeepBase() = default;
    virtual bool available() const { return false; }
    /** Le nom public du personnage. */
    virtual std::string name() const { return ""; }
    /** Appelé une fois, avant tout autre appel. */
    virtual void attach(TAssistantHost& /*host*/) {}
    /** Répond à un message écrit, en tenant compte des tours précédents. */
    virtual void say(const std::string& text, const std::vector<TAgentTurn>& history, const Reply& reply);
    /** Répond à un message vocal. */
    virtual void talk(const TFile& audio, const std::vector<TAgentTurn>& history, const Reply& reply);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::TAssistantDeepBase;
    using ::ai::tambo::tmodeler::TAssistantHost;
}
