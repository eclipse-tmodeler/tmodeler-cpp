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
#include "TncConfig.h"

namespace ai::tambo::tmodeler {

class TncSocket {
public:
    virtual ~TncSocket() = default;
    virtual void close(int code = 1000, const std::string& reason = "") = 0;
};

class TncSocketListener {
public:
    virtual ~TncSocketListener() = default;
    virtual void onOpen() = 0;
    virtual void onMessage(const std::string& text) = 0;
    virtual void onClosed(int code, const std::string& reason) = 0;
    virtual void onFailure(const std::string& error) = 0;
};

/** Quelques valeurs gardées d'un démarrage à l'autre : le jeton push, le dernier utilisateur. */
class TncStore {
public:
    virtual ~TncStore() = default;
    virtual std::optional<std::string> get(const std::string& key) = 0;
    /** Rien : la valeur est oubliée. */
    virtual void put(const std::string& key, const std::optional<std::string>& value) = 0;
};

/** Tout ce qui dépend de l'appareil : WebSocket, HTTP, valeurs gardées, premier plan, jeton push, notification du système. */
class TncPlatform {
public:
    using Headers = std::map<std::string, std::string>;
    /** Un des deux est vide : le jeton, ou l'erreur. */
    using OnToken = std::function<void(const std::string& token, const std::string& error)>;

    virtual ~TncPlatform() = default;
    virtual TncStore& store() = 0;
    /** Ce qui est dit au serveur : android, ios, web, jvm, cpp. */
    virtual std::string name() const = 0;
    virtual std::string appId() const = 0;
    virtual void log(const std::string& tag, const std::string& message) = 0;
    virtual bool isForeground() const { return true; }
    /** `nullptr` si l'appareil ne sait pas ouvrir de WebSocket. */
    virtual std::shared_ptr<TncSocket> openSocket(const std::string& url, std::int64_t pingIntervalMs, const Headers& headers, std::shared_ptr<TncSocketListener> listener) = 0;
    /** Envoie ce JSON ; [onDone] reçoit le code HTTP, ou -1 si le réseau n'a pas répondu. */
    virtual void post(const std::string& url, const std::string& json, const Headers& headers, std::function<void(int code)> onDone) = 0;
    virtual bool pushAvailable() const { return false; }
    virtual void fetchPushToken(const TncFcmConfig& config, const OnToken& onResult) = 0;
    virtual void showNotification(const TncNotice& notice, const TncFcmConfig& config) = 0;
};

/**
 * L'appareil par défaut du C++ : il note tout dans le journal et garde ses valeurs en mémoire. Il n'a pas de réseau, parce que le C++ n'en
 * a pas de base : `Tnc::platform(…)` en donne un autre.
 */
std::shared_ptr<TncPlatform> tncPlatform();

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::notifs {
    using ::ai::tambo::tmodeler::tncPlatform;
    using ::ai::tambo::tmodeler::TncPlatform;
    using ::ai::tambo::tmodeler::TncSocket;
    using ::ai::tambo::tmodeler::TncSocketListener;
    using ::ai::tambo::tmodeler::TncStore;
}
