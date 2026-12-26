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
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../../extension/TFacade.h"
#include "../../extension/intelligence/core/TAgentDeepBase.h"
#include "TAgentConfig.h"

namespace ai::tambo::tmodeler {

/**
 * Pilote une application TModeler par des phrases.
 *
 *     TModeler::start().synchronization(TBridge::start()).intelligence(TAi::start());
 *     TAgent::config([](TAgentConfig& c) { c.command(…); c.confirm(…); });
 *     TAgent::ask("crée une tâche « Relire la doc » pour demain", [](const TAgentReply& reply) { … });
 *
 * `TAgent` porte les réglages, la liste fermée des commandes, la confirmation et le journal. Le modèle de langage est dans le moteur
 * d'intelligence artificielle (`TAiEngine::agentDeep`), ou dans celui de [engine].
 */
class TAgent : private TAgentHost, private TFacade<TAgentConfig, TAgentDeepBase> {
public:
    using Reply = std::function<void(const TAgentReply& reply)>;

    static TAgent& getInstance();
    static TAgent& config(const std::function<void(TAgentConfig&)>& block);
    /** Donne une instruction ; la réponse arrive sur le fil de l'écran. [history] et [persona] servent à [TAssistant]. */
    static void ask(const std::string& instruction, const std::vector<TAgentTurn>& history, const std::optional<std::string>& persona, Reply reply);
    static void ask(const std::string& instruction, Reply reply) { ask(instruction, {}, std::nullopt, std::move(reply)); }
    /** Toutes les commandes demandées par le modèle depuis le démarrage. */
    static std::vector<TAgentLog> journal() { return getInstance().since(0); }

    /** Vrai si un moteur est branché. */
    bool available() { return deep()->available(); }
    /** Celles déclarées, celles du catalogue d'opérations, la lecture des modèles, et la boîte à questions. */
    std::vector<TAgentCommand> commands() override;
    /** Un autre moteur que celui de l'intelligence artificielle ; `nullptr` : de nouveau celui-là. */
    TAgent& engine(std::shared_ptr<TAgentDeepBase> deep) { give(std::move(deep)); return *this; }
    /** Libère le modèle chargé en mémoire. */
    void release() { deep()->release(); }

private:
    TAgent() = default;
    TAgentConfig& config() override { return rules(); }
    void call(const TAgentCall& call, const TAgentDone& result) override;
    void log(const std::string& message) override;

    std::shared_ptr<TAgentDeepBase> deep();
    void loadCatalog(const std::function<void()>& then);
    static TAgentCommand reading(const TmsGb& tms);
    static TAgentCommand choosing(const TAgentConfig::Choose& choose);
    void execute(const TAgentCommand& command, const TAgentCall& call, const TAgentDone& result);
    void record(const TAgentCall& call, bool writes, TAgentStatus status, const std::optional<std::string>& detail, const std::optional<std::string>& display = std::nullopt);
    std::vector<TAgentLog> since(std::size_t before) const;

    /** Les opérations de l'application, lues une fois par réglage. */
    std::optional<std::vector<TAgentCommand>> _catalog;
    std::vector<TAgentLog> _journal;
    std::optional<std::string> _instruction;
    int _steps = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::agent {
    using ::ai::tambo::tmodeler::TAgent;
}
