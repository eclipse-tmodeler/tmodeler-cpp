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

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../../ms/TmsGb.h"
#include "TAgentCommand.h"

namespace ai::tambo::tmodeler {

enum class TAgentStatus { DONE, FAILED, REFUSED, UNKNOWN_COMMAND };

std::string name(TAgentStatus status);

/** Une ligne du journal : une commande demandée par le modèle, quand, pourquoi, et comment elle a fini. */
struct TAgentLog {
    /** Des millisecondes depuis 1970. */
    std::int64_t time = 0;
    std::optional<std::string> instruction;
    std::string command;
    std::map<std::string, std::string> args;
    bool writes = false;
    TAgentStatus status = TAgentStatus::DONE;
    std::optional<std::string> detail;
    /** Le texte montré tel quel à l'utilisateur ([TAgentResult::display]). */
    std::optional<std::string> display;
};

/**
 * Un tour de conversation passé, rendu au modèle pour qu'il suive. [role] : « user » ou « assistant ». [calls] : les commandes de ce tour,
 * telles qu'elles se sont passées ; sans elles, il croit avoir répondu de tête et se met à deviner.
 */
struct TAgentTurn {
    std::string role, text;
    std::vector<TAgentLog> calls;
    static TAgentTurn user(std::string text) { return { "user", std::move(text), {} }; }
    static TAgentTurn assistant(std::string text, std::vector<TAgentLog> calls = {}) { return { "assistant", std::move(text), std::move(calls) }; }
};

/** La réponse finale : le texte pour l'utilisateur, les commandes lancées, et l'erreur s'il y en a une. */
struct TAgentReply {
    std::optional<std::string> text;
    std::vector<TAgentLog> calls;
    std::optional<std::string> error, model;
};

/** Une question à réponses fermées, posée à l'utilisateur (`TAgentConfig::choose`). */
struct TAgentChoice {
    std::string question;
    std::vector<std::string> options;
    bool multiple = false;
};

/**
 * Les réglages de [TAgent] :
 *
 *     TAgent::config([](TAgentConfig& c) {
 *         c.command("create_task", "Créer une tâche", true, [](TAgentCommandBuilder& it) {
 *             it.param("title", "Titre de la tâche");
 *             it.run([](const TAgentArgs& args, const TAgentDone& done) { …; done(TAgentResult::ok("tâche créée")); });
 *         });
 *         c.confirm([](const TAgentCall& call, const std::function<void(bool)>& answer) { answer(askUser(call.command)); });
 *     });
 */
class TAgentConfig {
public:
    using Confirm = std::function<void(const TAgentCall& call, const std::function<void(bool yes)>& answer)>;
    using Choose = std::function<void(const TAgentChoice& choice, const std::function<void(const std::vector<std::string>& picked)>& answer)>;
    using Journal = std::function<void(const TAgentLog& line)>;

    /** Le modèle de langage, par son nom ou son chemin : le moteur sait le lire. */
    std::optional<std::string> model;
    /** La consigne générale : le rôle, le ton, la langue. */
    std::optional<std::string> instructions;
    /** Combien de commandes au plus pour une instruction. */
    int maxSteps = 5;
    std::string logTag = "TAgent";

    /** Les opérations de l'application, décrites de l'extérieur : `TAgent` en fait ses commandes, sans code dans l'application. */
    void operations(std::shared_ptr<TAgentOperations> source) { _operations = std::move(source); }
    /** Les modèles qu'il peut lire, par leur gestionnaire ou leur nom : `models(Task::tms, "Message")`. */
    template <class... M>
    void models(const M&... one) { (readable(one), ...); }
    /** Sa boîte à questions : il propose des réponses, l'utilisateur en choisit. Sans elle, il pose ses questions en texte. */
    void choose(Choose block) { _choose = std::move(block); }
    /** Ajoute une commande à la liste fermée ; du même nom, elle remplace la précédente. */
    void command(const std::string& name, const std::string& description, bool writes, const std::function<void(TAgentCommandBuilder&)>& block);
    void command(const std::string& name, const std::string& description, const std::function<void(TAgentCommandBuilder&)>& block) { command(name, description, false, block); }
    /** Demande l'accord de l'utilisateur avant toute commande qui écrit ou envoie ; sans ce bloc, elles sont refusées. */
    void confirm(Confirm block) { _confirm = std::move(block); }
    /** Reçoit chaque ligne du journal, pour l'enregistrer par exemple. */
    void journal(Journal block) { _journal = std::move(block); }

private:
    friend class TAgent;
    void readable(const TmsGb& tms);
    void readable(const std::string& name);
    std::vector<TAgentCommand> _commands;
    std::vector<TmsGb> _models;
    std::shared_ptr<TAgentOperations> _operations;
    Confirm _confirm;
    Choose _choose;
    Journal _journal;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::agent {
    using ::ai::tambo::tmodeler::TAgentChoice;
    using ::ai::tambo::tmodeler::TAgentConfig;
    using ::ai::tambo::tmodeler::TAgentLog;
    using ::ai::tambo::tmodeler::TAgentReply;
    using ::ai::tambo::tmodeler::TAgentStatus;
    using ::ai::tambo::tmodeler::TAgentTurn;
}
