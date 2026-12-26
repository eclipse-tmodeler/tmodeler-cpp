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
#include "../../extension/intelligence/core/TAssistantDeepBase.h"

namespace ai::tambo::tmodeler {

/** Les réglages du personnage, tous facultatifs. */
class TAssistantConfig {
public:
    /** Son nom ; rien : celui du moteur. */
    std::optional<std::string> name;
    /** La consigne de l'application, ajoutée à la personnalité du personnage : ton, sujet, public. */
    std::optional<std::string> personality;
    /** La langue de ses réponses. */
    std::string language = "fr";
    /** Combien de tours de conversation sont rendus au modèle. */
    int maxHistory = 20;
    std::string logTag = "TAssistant";
};

struct TAssistantReply {
    std::optional<std::string> text;
    /** Ce qu'il a entendu, pour un message vocal. */
    std::optional<std::string> heard;
    /** Les commandes lancées pendant ce tour. */
    std::vector<TAgentLog> calls;
    std::optional<std::string> error, model;
};

/**
 * Un personnage avec qui l'on parle, et qui agit dans l'application par [TAgent].
 *
 *     TAssistant::say("Quelles tâches pour demain ?", [](const TAssistantReply& r) { show(r.text ? *r.text : *r.error); });
 *
 * Il garde la conversation. Le personnage lui-même est dans le moteur d'intelligence artificielle (`TAiEngine::assistantDeep`).
 */
class TAssistant : private TAssistantHost, private TFacade<TAssistantConfig, TAssistantDeepBase> {
public:
    using Reply = std::function<void(const TAssistantReply& reply)>;

    static TAssistant& getInstance();
    static TAssistant& config(const std::function<void(TAssistantConfig&)>& block);
    /** Un message écrit ; la réponse arrive sur le fil de l'écran. */
    static void say(const std::string& text, Reply reply);
    /** Un message vocal. */
    static void talk(const TFile& audio, Reply reply);
    /** Oublie la conversation. */
    static void clear();
    static std::string name();

    /** Vrai si un moteur est branché. */
    bool available() { return deep()->available(); }
    std::vector<TAgentTurn> history() const;
    /** Un autre moteur que celui de l'intelligence artificielle ; `nullptr` : de nouveau celui-là. */
    TAssistant& engine(std::shared_ptr<TAssistantDeepBase> deep) { give(std::move(deep)); return *this; }

private:
    TAssistant() = default;
    TAssistantConfig& config() override { return rules(); }
    void log(const std::string& message) override;

    std::shared_ptr<TAssistantDeepBase> deep();
    std::vector<TAgentTurn> recent() const;
    void remember(const std::optional<std::string>& said, const TAssistantReply& r, const Reply& reply);

    std::vector<TAgentTurn> _history;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::assistant {
    using ::ai::tambo::tmodeler::TAssistant;
    using ::ai::tambo::tmodeler::TAssistantConfig;
    using ::ai::tambo::tmodeler::TAssistantReply;
}
