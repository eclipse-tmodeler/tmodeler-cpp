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
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace ai::tambo::tmodeler {

class TncConfig;
class TncPlatform;
class TncSignalGb;
enum class TncChannel;
enum class TncState;

/**
 * Ce que `Tnc` met à la disposition de son moteur profond ([TncDeepBase]).
 * Le moteur ne connaît ni les écouteurs ni les observateurs : il remet les signaux à [deliver] et publie ses états.
 */
class TncHost {
public:
    virtual ~TncHost() = default;
    virtual TncConfig& config() = 0;
    virtual TncPlatform& platform() = 0;
    /** L'id serveur de l'utilisateur connecté, à défaut le dernier mémorisé ; rien si aucun. */
    virtual std::optional<std::int64_t> userId() = 0;
    virtual void setState(TncChannel channel, TncState state, const std::string& detail = "") = 0;
    /** Distribue un signal aux observateurs et aux écouteurs (`Tnc::listen`). */
    virtual void deliver(const std::shared_ptr<TncSignalGb>& notif, TncChannel source) = 0;
    /** Annonce un nouveau jeton push (démarrage ou rotation). */
    virtual void pushTokenChanged(const std::string& token) = 0;
    virtual void log(const std::string& message) = 0;
};

/**
 * La partie profonde des notifications instantanées : connexion, reconnexion, protocole, jeton push, dédoublonnage.
 * Elle appartient à la synchronisation (TBridge) et se branche par `TSyncEngine::tncDeep`. Sans moteur, `Tnc` est inactif.
 */
class TncDeepBase {
public:
    virtual ~TncDeepBase() = default;
    /** Vrai si ce moteur sait réellement gérer les notifications instantanées. */
    virtual bool available() const { return false; }
    /** Appelé une fois, avant tout autre appel. */
    virtual void attach(TncHost& /*host*/) {}
    /** Un utilisateur est connecté : ouvrir les canaux configurés. */
    virtual void start(std::int64_t /*userId*/) {}
    /** Ferme les canaux ; [unregisterPush] retire aussi le jeton push du serveur. */
    virtual void stop(bool /*unregisterPush*/) {}
    virtual void reconnect() {}
    /** Les canaux sont déjà ouverts, ou en cours de connexion. */
    virtual bool isAlive() const { return false; }
    virtual void onPushToken(const std::string& /*token*/) {}
    virtual void onPushMessage(const std::map<std::string, std::string>& /*data*/) {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::TncDeepBase;
    using ::ai::tambo::tmodeler::TncHost;
}
