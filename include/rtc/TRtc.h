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
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include "../extension/TFacade.h"
#include "../extension/synchronization/core/TRtcDeepBase.h"

namespace ai::tambo::tmodeler {

/** Les réglages de [TRtc] : l'application du serveur (nom des tables), la route, le jeton de la personne. */
class TRtcConfig {
public:
    /** Le nom de l'application du serveur, devant celui des tables : « ShopApp » donne `ShopApp_rtccall`. */
    std::string app;
    /** La route des lives sur le serveur (les demandes partent sur `root + "calls/"`). */
    std::string root = "rtc/";
    /** Le jeton de session de la personne (vide : invité) ; envoyé avec chaque demande, le serveur décide des droits. */
    std::function<std::string()> token = [] { return std::string(); };
    std::string dbDir = "db/";
    /** À augmenter pour repartir d'une base locale vide. */
    int dbVersion = 1;
    /** La bande passante des demandes (`TApp`). */
    int bandwidth = 6;
};

/** La réponse du serveur : [json] = ce que son application a rendu (live, ticket, compte rendu…). */
struct TRtcReply {
    bool ok = false;
    std::string json, error;
};

/** Un événement de live reçu en direct : [type] = started, ended ou changed. */
struct TRtcEvent {
    std::string type, code, context, json;
};

class TRtcSubscription {
public:
    explicit TRtcSubscription(std::function<void()> off) : _off(std::move(off)) {}
    void cancel() { if (_off) std::exchange(_off, nullptr)(); }

private:
    std::function<void()> _off;
};

/**
 * Les lives de TModeler : audio, vidéo, partage d'écran, commentaires, présences et compte rendu.
 *
 * ```
 * TRtc::config([](TRtcConfig& c) { c.app = "ShopApp"; c.root = "tm/rtc/"; });
 * TRtc::start("daily", "Daily", "…", "team:12", [](const TRtcReply& r) { … });   // le live (JSON)
 * TRtc::join(code, name, [](const TRtcReply& r) { … });                           // ticket {url, token, room}
 * TRtc::listen([](const TRtcEvent& e) { … });                                     // commencé, fini, en direct
 * ```
 * Sa partie profonde ([TRtcDeepBase]) vient du moteur de synchronisation (`TSyncEngine::rtcDeep`).
 */
class TRtc : private TRtcHost, private TFacade<TRtcConfig, TRtcDeepBase> {
public:
    using Reply = std::function<void(const TRtcReply&)>;
    using Listener = std::function<void(const TRtcEvent&)>;

    static TRtc& getInstance();
    static TRtc& config(const std::function<void(TRtcConfig&)>& block);
    static TRtc& open(const std::any& context, const std::shared_ptr<TServerConfigBase>& server);
    static bool available();
    static void call(const std::string& action, const std::map<std::string, std::string>& args, const Reply& reply);

    /** Lance un live. */
    static void start(const std::string& kind, const std::string& title, const std::string& objective, const std::string& context, const Reply& reply) {
        call("start", { { "kind", kind }, { "title", title }, { "objective", objective }, { "context", context } }, reply);
    }
    /** Le ticket d'entrée d'une personne. */
    static void join(const std::string& code, const std::string& name, const Reply& reply) { call("join", { { "code", code }, { "name", name } }, reply); }
    /** Termine le live : le serveur fait le compte rendu. */
    static void end(const std::string& code, const Reply& reply) { call("end", { { "code", code } }, reply); }
    /** Le live en cours pour ce contexte, s'il y en a un. */
    static void state(const std::string& context, const Reply& reply) { call("state", { { "context", context } }, reply); }
    static void report(const std::string& code, const Reply& reply) { call("report", { { "code", code } }, reply); }
    static TRtcSubscription listen(Listener onEvent);

private:
    TRtc() = default;
    TRtcConfig& config() override { return rules(); }
    void deliver(const TRtcEvent& event) override;
    void log(const std::string& message) override;
    std::shared_ptr<TRtcDeepBase> deep();

    std::vector<std::shared_ptr<Listener>> _listeners;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::rtc {
    using ::ai::tambo::tmodeler::TRtc;
    using ::ai::tambo::tmodeler::TRtcConfig;
    using ::ai::tambo::tmodeler::TRtcEvent;
    using ::ai::tambo::tmodeler::TRtcReply;
    using ::ai::tambo::tmodeler::TRtcSubscription;
}
