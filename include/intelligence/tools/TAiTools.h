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
#include "../../core/Json.h"
#include "../../extension/TFacade.h"
#include "../../extension/intelligence/core/TAiToolsDeepBase.h"

namespace ai::tambo::tmodeler {

class TAiToolsConfig {
public:
    std::string logTag = "TAiTools";
};

/** Le résultat d'un outil ; sa forme dépend de l'outil : un texte, un nombre, oui ou non, un objet, une liste. */
class TAiResult {
public:
    TAiResult(bool ok, Json data, std::optional<std::string> error) : data(std::move(data)), _ok(ok), _error(std::move(error)) {}
    static TAiResult ok(Json data) { return { true, std::move(data), std::nullopt }; }
    static TAiResult error(std::string message) { return { false, nullptr, std::move(message) }; }
    bool ok() const { return _ok; }
    const std::optional<std::string>& error() const { return _error; }

    std::optional<std::string> text() const;
    std::optional<bool> boolean() const;
    std::optional<double> number() const;
    /** L'objet ou la liste ; `nullptr` si le résultat n'en est pas un. */
    const Json* obj() const { return data.is_object() ? &data : nullptr; }
    const Json* array() const { return data.is_array() ? &data : nullptr; }
    Json data;

private:
    bool _ok;
    std::optional<std::string> _error;
};

/**
 * Les modèles d'intelligence artificielle du serveur, appelés depuis l'application : `TAiTools::ocr(file, [](const TAiResult& r) { … });`.
 *
 * Pour les données de l'application, rien à appeler ici : le serveur lance lui-même les modèles quand une `TFeature` arrive. Chaque appel
 * passe par le moteur d'intelligence artificielle (`TAiEngine::toolsDeep`) ; sans lui, il rend une erreur. La réponse arrive sur le fil de
 * l'écran.
 */
class TAiTools : private TAiToolsHost, private TFacade<TAiToolsConfig, TAiToolsDeepBase> {
public:
    using Result = std::function<void(const TAiResult& result)>;
    using Text = std::string;
    using Maybe = std::optional<std::string>;

    static TAiTools& getInstance();
    static TAiTools& config(const std::function<void(TAiToolsConfig&)>& block);

    // ------------------------------------------------------------ un son
    /** Le texte dit dans un fichier audio ; [language] : celle qui est parlée, si on la connaît. */
    static void transcribe(const TFile& file, const Maybe& language, Result result);
    static void transcribe(const TFile& file, Result result) { transcribe(file, std::nullopt, std::move(result)); }
    static void hasSpeech(const TFile& file, Result result);

    // ------------------------------------------------------------ un texte
    static void language(const Text& text, Result result);
    static void translate(const Text& text, const Text& target, const Maybe& source, Result result);
    static void translate(const Text& text, const Text& target, Result result) { translate(text, target, std::nullopt, std::move(result)); }
    static void toxicity(const Text& text, Result result);
    static void embed(const Text& text, Result result);
    static void similarity(const Text& textA, const Text& textB, Result result);
    static void summarize(const Text& text, const Text& lang, Result result);
    static void summarize(const Text& text, Result result) { summarize(text, "fr", std::move(result)); }
    static void classify(const Text& text, const std::vector<std::string>& labels, Result result);
    static void draftReply(const Text& text, const Maybe& context, const Text& lang, Result result);
    static void draftReply(const Text& text, Result result) { draftReply(text, std::nullopt, "fr", std::move(result)); }

    // ------------------------------------------------------------ une image
    static void ocr(const TFile& file, Result result);
    static void imageHash(const TFile& file, Result result);
    static void describeImage(const TFile& file, Result result);
    /** Tout ce qu'on voit sur l'image, transcrit sans juger. */
    static void see(const TFile& file, Result result);
    /** Répond à cette question sur l'image. */
    static void look(const TFile& file, const Text& question, Result result);
    static void classifyImage(const TFile& file, const std::vector<std::string>& labels, Result result);

    // ------------------------------------------------------------ n'importe quel outil du serveur
    static void call(const Text& tool, const Json& args, const std::optional<TFile>& file, Result result);
    static void call(const Text& tool, const Json& args, Result result) { call(tool, args, std::nullopt, std::move(result)); }

    /** Le même appel, sans changer de fil : pour le code qui est déjà sur un fil de travail. */
    void callDirect(const Text& tool, const Json& args, const std::optional<TFile>& file, const Result& result);
    /** Vrai si un moteur est branché. */
    bool available() { return deep()->available(); }
    /** Un autre moteur que celui de l'intelligence artificielle ; `nullptr` : de nouveau celui-là. */
    TAiTools& engine(std::shared_ptr<TAiToolsDeepBase> deep) { give(std::move(deep)); return *this; }

private:
    TAiTools() = default;
    TAiToolsConfig& config() override { return rules(); }
    void log(const std::string& message) override;
    std::shared_ptr<TAiToolsDeepBase> deep();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::tools {
    using ::ai::tambo::tmodeler::TAiResult;
    using ::ai::tambo::tmodeler::TAiTools;
    using ::ai::tambo::tmodeler::TAiToolsConfig;
}
