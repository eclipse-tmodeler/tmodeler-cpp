/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "intelligence/tools/TAiTools.h"
#include <stdexcept>
#include "core/Log.h"
#include "extension/intelligence/TAiEngine.h"
#include "modeler/TModeler.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace {
const char* const ABSENT = "pas disponible dans cette version";
}

std::optional<std::string> TAiResult::text() const { return data.is_string() ? std::optional<std::string>(data.get<std::string>()) : std::nullopt; }

std::optional<bool> TAiResult::boolean() const {
    if (data.is_boolean()) return data.get<bool>();
    if (data == "true") return true;
    return data == "false" ? std::optional<bool>(false) : std::nullopt;
}

std::optional<double> TAiResult::number() const {
    if (data.is_number()) return data.get<double>();
    const std::string written = text().value_or("");
    try {
        std::size_t read = 0;
        const double v = std::stod(written, &read);
        if (read == written.size()) return v;
    }
    catch (const std::exception&) {}                        // pas un nombre, ou trop grand
    return std::nullopt;
}

void TAiToolsDeepBase::call(const std::string&, const Json&, const std::optional<TFile>&, const std::function<void(const TAiResult&)>& result) {
    result(TAiResult::error(ABSENT));
}

TAiTools& TAiTools::getInstance() {
    static TAiTools* one = new TAiTools();
    return *one;
}

TAiTools& TAiTools::config(const std::function<void(TAiToolsConfig&)>& block) {
    getInstance().rules(block);
    return getInstance();
}

std::shared_ptr<TAiToolsDeepBase> TAiTools::deep() { return attached<TAiToolsHost>(TModeler::getInstance().aiEngine().toolsDeep, *this); }

void TAiTools::log(const std::string& message) { Log::d(rules().logTag + ": " + message); }

void TAiTools::call(const Text& tool, const Json& args, const std::optional<TFile>& file, Result result) {
    const auto engine = getInstance().deep();
    if (!engine->available()) return result(TAiResult::error(ABSENT));
    TGate::back([=] {
        engine->call(tool, args, file, [result](const TAiResult& r) { TGate::main([result, r] { result(r); }); });
    }, [result](const std::exception& e) {
        TGate::main([result, why = std::string(e.what())] { result(TAiResult::error(why)); });
    });
}

void TAiTools::callDirect(const Text& tool, const Json& args, const std::optional<TFile>& file, const Result& result) {
    const auto engine = deep();
    if (engine->available()) engine->call(tool, args, file, result);
    else result(TAiResult::error(ABSENT));
}

// ---------------------------------------------------------------- les outils

void TAiTools::transcribe(const TFile& file, const Maybe& language, Result result) {
    Json args = Json::object();
    if (language) args["language"] = *language;
    call("transcribe", args, file, std::move(result));
}
void TAiTools::hasSpeech(const TFile& file, Result result) { call("has_speech", Json::object(), file, std::move(result)); }

void TAiTools::language(const Text& text, Result result) { call("language", { { "text", text } }, std::move(result)); }
void TAiTools::translate(const Text& text, const Text& target, const Maybe& source, Result result) {
    Json args = { { "text", text }, { "target", target } };
    if (source) args["source"] = *source;
    call("translate", args, std::move(result));
}
void TAiTools::toxicity(const Text& text, Result result) { call("toxicity", { { "text", text } }, std::move(result)); }
void TAiTools::embed(const Text& text, Result result) { call("embed", { { "text", text } }, std::move(result)); }
void TAiTools::similarity(const Text& textA, const Text& textB, Result result) { call("similarity", { { "text_a", textA }, { "text_b", textB } }, std::move(result)); }
void TAiTools::summarize(const Text& text, const Text& lang, Result result) { call("summarize", { { "text", text }, { "lang", lang } }, std::move(result)); }
void TAiTools::classify(const Text& text, const std::vector<std::string>& labels, Result result) {
    call("classify", { { "text", text }, { "labels", labels } }, std::move(result));
}
void TAiTools::draftReply(const Text& text, const Maybe& context, const Text& lang, Result result) {
    Json args = { { "text", text }, { "lang", lang } };
    if (context) args["context"] = *context;
    call("draft_reply", args, std::move(result));
}

void TAiTools::ocr(const TFile& file, Result result) { call("ocr", Json::object(), file, std::move(result)); }
void TAiTools::imageHash(const TFile& file, Result result) { call("image_hash", Json::object(), file, std::move(result)); }
void TAiTools::describeImage(const TFile& file, Result result) { call("describe_image", Json::object(), file, std::move(result)); }
void TAiTools::see(const TFile& file, Result result) { call("see", Json::object(), file, std::move(result)); }
void TAiTools::look(const TFile& file, const Text& question, Result result) { call("look", { { "question", question } }, file, std::move(result)); }
void TAiTools::classifyImage(const TFile& file, const std::vector<std::string>& labels, Result result) {
    call("classify_image", { { "labels", labels } }, file, std::move(result));
}

} // namespace ai::tambo::tmodeler
