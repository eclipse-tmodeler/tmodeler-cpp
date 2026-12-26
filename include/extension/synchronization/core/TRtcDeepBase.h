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
#include <string>

namespace ai::tambo::tmodeler {

class TRtcConfig;
class TServerConfigBase;
struct TRtcEvent;
struct TRtcReply;

/** Ce que `TRtc` met à la disposition de son moteur profond ([TRtcDeepBase]). */
class TRtcHost {
public:
    virtual ~TRtcHost() = default;
    virtual TRtcConfig& config() = 0;
    /** Distribue un événement de live (commencé, fini, changé) aux écouteurs (`TRtc::listen`). */
    virtual void deliver(const TRtcEvent& event) = 0;
    virtual void log(const std::string& message) = 0;
};

/**
 * La partie profonde des lives : les demandes au serveur (lancer, rejoindre, terminer, état, compte rendu) et les événements reçus.
 * Elle appartient à la synchronisation (TBridge) et se branche par `TSyncEngine::rtcDeep`. Sans moteur, `TRtc` répond « pas disponible dans cette version ».
 */
class TRtcDeepBase {
public:
    virtual ~TRtcDeepBase() = default;
    virtual bool available() const { return false; }
    virtual void attach(TRtcHost& /*host*/) {}
    /** Ouvre la base locale des demandes (une seule fois). */
    virtual void open(const std::any& /*context*/, const std::shared_ptr<TServerConfigBase>& /*server*/) {}
    /** Une demande au serveur ; la réponse porte le JSON qu'il rend. */
    virtual void call(const std::string& action, const std::map<std::string, std::string>& args, const std::function<void(const TRtcReply&)>& reply);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::TRtcDeepBase;
    using ::ai::tambo::tmodeler::TRtcHost;
}
