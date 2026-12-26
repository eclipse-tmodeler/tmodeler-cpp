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

#include <any>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

struct TAgentParam {
    std::string name, description;
    bool required = true;
};

/** Ce que reçoit une commande : les valeurs que le modèle a tirées de l'instruction. */
class TAgentArgs {
public:
    TAgentArgs(std::map<std::string, std::string> values = {}) : values(std::move(values)) {}
    std::optional<std::string> operator[](const std::string& name) const;
    std::string string(const std::string& name, const std::string& otherwise = "") const { return (*this)[name].value_or(otherwise); }
    /** Rien si elle manque, ou si ce n'est pas un nombre entier. */
    std::optional<std::int64_t> number(const std::string& name) const;
    std::map<std::string, std::string> values;
};

/**
 * Ce que rend une commande, au modèle et à l'application : `TAgentResult::ok("tâche créée")`, `TAgentResult::error("titre vide")`.
 * [display] est montré tel quel à l'utilisateur (une page à lire), sans attendre que le modèle le reformule : lui ne reçoit que [text].
 */
class TAgentResult {
public:
    TAgentResult(bool ok, std::optional<std::string> text, std::any data = {}, std::optional<std::string> display = std::nullopt)
        : text(std::move(text)), data(std::move(data)), display(std::move(display)), _ok(ok) {}
    bool ok() const { return _ok; }
    static TAgentResult ok(std::optional<std::string> text, std::any data = {}, std::optional<std::string> display = std::nullopt) {
        return { true, std::move(text), std::move(data), std::move(display) };
    }
    static TAgentResult error(std::string text) { return { false, std::move(text) }; }
    std::optional<std::string> text;
    std::any data;
    std::optional<std::string> display;

private:
    bool _ok;
};

/** Reçoit la réponse d'une commande. */
using TAgentDone = std::function<void(const TAgentResult& result)>;

/**
 * Une opération de l'application, décrite de l'extérieur : `TAgent` en fait une commande sans que l'application écrive rien.
 * [data] garde ce qu'il faut à la source pour la lancer (méthode, chemin, types…).
 */
struct TAgentOperation {
    std::string name, description;
    std::vector<TAgentParam> params;
    bool writes = false;
    std::map<std::string, std::string> data;
};

/**
 * Une source d'opérations : le catalogue des actions de l'application, et la façon de les lancer (souvent une seule `TFeature`).
 * `TAgent` le lit avant la première instruction ; ses garde-fous restent : liste fermée, confirmation avant d'écrire, journal.
 */
class TAgentOperations {
public:
    virtual ~TAgentOperations() = default;
    virtual void catalog(const std::function<void(const std::vector<TAgentOperation>& all)>& done) = 0;
    virtual void run(const TAgentOperation& operation, const TAgentArgs& args, const TAgentDone& done) = 0;
};

/** Une commande demandée par le modèle. */
struct TAgentCall {
    std::string command;
    TAgentArgs args;
};

/** Une commande autorisée : une action de l'application, le plus souvent une `TFeature`, ou une lecture. */
struct TAgentCommand {
    using Run = std::function<void(const TAgentArgs& args, const TAgentDone& done)>;
    std::string name, description;
    std::vector<TAgentParam> params;
    /** Elle écrit ou envoie : elle demande alors une confirmation (`TAgentConfig::confirm`). */
    bool writes = false;
    Run run;
};

/** Ce que reçoit le bloc de `TAgentConfig::command`. */
class TAgentCommandBuilder {
public:
    void param(std::string name, std::string description, bool required = true) { _made.params.push_back({ std::move(name), std::move(description), required }); }
    /** L'action elle-même : lancer la `TFeature` ou lire, puis appeler `done(…)`. */
    void run(TAgentCommand::Run block) { _made.run = std::move(block); }

private:
    friend class TAgentConfig;
    TAgentCommandBuilder(std::string name, std::string description, bool writes) : _made{ std::move(name), std::move(description), {}, writes, nullptr } {}
    TAgentCommand build() const;
    TAgentCommand _made;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::agent {
    using ::ai::tambo::tmodeler::TAgentArgs;
    using ::ai::tambo::tmodeler::TAgentCall;
    using ::ai::tambo::tmodeler::TAgentCommand;
    using ::ai::tambo::tmodeler::TAgentCommandBuilder;
    using ::ai::tambo::tmodeler::TAgentDone;
    using ::ai::tambo::tmodeler::TAgentOperation;
    using ::ai::tambo::tmodeler::TAgentOperations;
    using ::ai::tambo::tmodeler::TAgentParam;
    using ::ai::tambo::tmodeler::TAgentResult;
}
