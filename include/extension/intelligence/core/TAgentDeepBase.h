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
#include <vector>
#include "../../../intelligence/agent/TAgentConfig.h"

namespace ai::tambo::tmodeler {

/**
 * Ce que [TAgent] met à la disposition de son moteur profond. Le moteur ne lance jamais une commande lui-même : il passe par [call], qui
 * applique les garde-fous (liste fermée, confirmation avant d'écrire, journal).
 */
class TAgentHost {
public:
    virtual ~TAgentHost() = default;
    virtual const TAgentConfig& config() = 0;
    virtual std::vector<TAgentCommand> commands() = 0;
    /** Lance une commande demandée par le modèle ; refusée si elle est inconnue, ou si l'utilisateur dit non. */
    virtual void call(const TAgentCall& call, const TAgentDone& result) = 0;
    virtual void log(const std::string& message) = 0;
};

/** La partie profonde de [TAgent] : le modèle de langage, qui comprend l'instruction et choisit les commandes. Inactive sans moteur. */
class TAgentDeepBase {
public:
    virtual ~TAgentDeepBase() = default;
    virtual bool available() const { return false; }
    /** Appelé une fois, avant tout autre appel. */
    virtual void attach(TAgentHost& /*host*/) {}
    /**
     * Traite une instruction, et appelle `host.call(…)` autant de fois qu'il le faut. [history] : les tours précédents ; [persona] : la
     * consigne du personnage ([TAssistant]), placée avant celle de l'application.
     */
    virtual void ask(const std::string& /*instruction*/, const std::vector<TAgentTurn>& /*history*/, const std::optional<std::string>& /*persona*/,
                     const std::function<void(const TAgentReply&)>& reply) { reply({ std::nullopt, {}, "pas disponible dans cette version", std::nullopt }); }
    /** Libère le modèle chargé en mémoire. */
    virtual void release() {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::TAgentDeepBase;
    using ::ai::tambo::tmodeler::TAgentHost;
}
