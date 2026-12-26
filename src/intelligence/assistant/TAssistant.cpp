/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "intelligence/assistant/TAssistant.h"
#include <algorithm>
#include "core/Log.h"
#include "extension/intelligence/TAiEngine.h"
#include "modeler/TModeler.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace {

const TAssistantReply ABSENT{ std::nullopt, std::nullopt, {}, "pas disponible dans cette version", std::nullopt };

bool said(const std::optional<std::string>& text) { return text && text->find_first_not_of(" \t\r\n") != std::string::npos; }

} // namespace

void TAssistantDeepBase::say(const std::string&, const std::vector<TAgentTurn>&, const Reply& reply) { reply(ABSENT); }
void TAssistantDeepBase::talk(const TFile&, const std::vector<TAgentTurn>&, const Reply& reply) { reply(ABSENT); }

TAssistant& TAssistant::getInstance() {
    static TAssistant* one = new TAssistant();
    return *one;
}

TAssistant& TAssistant::config(const std::function<void(TAssistantConfig&)>& block) {
    getInstance().rules(block);
    return getInstance();
}

std::shared_ptr<TAssistantDeepBase> TAssistant::deep() { return attached<TAssistantHost>(TModeler::getInstance().aiEngine().assistantDeep, *this); }

std::string TAssistant::name() {
    TAssistant& me = getInstance();
    const auto mine = me.rules().name;
    return mine ? *mine : me.deep()->name();
}

void TAssistant::say(const std::string& text, Reply reply) {
    TAssistant& me = getInstance();
    const auto engine = me.deep();
    if (!engine->available()) return reply(ABSENT);
    engine->say(text, me.recent(), [&me, text, reply = std::move(reply)](const TAssistantReply& r) { me.remember(text, r, reply); });
}

void TAssistant::talk(const TFile& audio, Reply reply) {
    TAssistant& me = getInstance();
    const auto engine = me.deep();
    if (!engine->available()) return reply(ABSENT);
    engine->talk(audio, me.recent(), [&me, reply = std::move(reply)](const TAssistantReply& r) { me.remember(r.heard, r, reply); });
}

void TAssistant::clear() {
    TAssistant& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    me._history.clear();
}

std::vector<TAgentTurn> TAssistant::history() const {
    std::lock_guard<std::mutex> g(_lock);
    return _history;
}

std::vector<TAgentTurn> TAssistant::recent() const {
    const auto most = static_cast<std::size_t>(std::max(0, rules().maxHistory));
    std::lock_guard<std::mutex> g(_lock);
    return { _history.end() - static_cast<std::ptrdiff_t>(std::min(most, _history.size())), _history.end() };
}

void TAssistant::remember(const std::optional<std::string>& text, const TAssistantReply& r, const Reply& reply) {
    if (!r.error && said(text) && said(r.text)) {
        std::lock_guard<std::mutex> g(_lock);
        _history.push_back(TAgentTurn::user(*text));
        _history.push_back(TAgentTurn::assistant(*r.text, r.calls));
    }
    TGate::main([reply, r] { reply(r); });
}

void TAssistant::log(const std::string& message) { Log::d(rules().logTag + ": " + message); }

} // namespace ai::tambo::tmodeler
