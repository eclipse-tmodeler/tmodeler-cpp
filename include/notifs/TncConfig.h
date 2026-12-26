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
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

class TncSignalGb;

/** Par où arrive une notification instantanée. */
enum class TncChannel { WEBSOCKET, FCM };

enum class TncState { IDLE, CONNECTING, CONNECTED, RECONNECTING, DISCONNECTED, ERROR_ };

/** Que faire d'un message push reçu pendant que l'application est à l'écran : la WebSocket fait déjà le travail. */
enum class TncForeground { IGNORE_, DELIVER, SHOW };

std::string name(TncChannel channel);
std::string name(TncState state);

/** Est prévenu de tout ce qui arrive à [Tnc] : l'état des canaux, les signaux reçus, l'utilisateur. */
class TncObserver {
public:
    virtual ~TncObserver() = default;
    virtual void onConnectionChanged(TncChannel /*channel*/, TncState /*state*/, const std::string& /*detail*/) {}
    virtual void onNotif(TncSignalGb& /*notif*/, TncChannel /*source*/) {}
    /** Rien : plus personne n'est connecté. */
    virtual void onUserChanged(const std::any& /*user*/, std::optional<std::int64_t> /*userId*/) {}
    virtual void onPushToken(const std::string& /*token*/) {}
};

/** Une notification du système, à montrer quand l'application n'est pas à l'écran. */
struct TncNotice {
    std::string title, body;
    int id = 0;
    std::map<std::string, std::string> data;
};

class TncWebSocketConfig {
public:
    bool enabled = false;
    /** Le chemin, sous [TncConfig::host] ; `{userId}` devient l'id serveur de l'utilisateur. */
    std::string path = "ws/notifications/{userId}/";
    /** L'adresse entière (ws, wss, http ou https) : elle passe avant l'hôte et le chemin. */
    std::string url;
    std::int64_t reconnectDelayMs = 3'000;
    std::int64_t maxReconnectDelayMs = 30'000;
    /** Par combien le délai est multiplié d'un essai au suivant ; 1 : toujours le même. */
    double backoff = 1.0;
    std::int64_t pingIntervalMs = 30'000;
    std::map<std::string, std::string> headers;
    /** La clé de la trame JSON qui porte le signal ; sans elle, la trame entière est le signal. */
    std::string payloadKey = "payload";
    /** Ne rien faire d'un signal sans id serveur. */
    bool requireServed = true;
};

/** Web Push par Firebase Cloud Messaging : les valeurs de l'application Web du projet Firebase. */
class TncWebPushConfig {
public:
    std::string apiKey, projectId, messagingSenderId, appId;
    /** La clé publique VAPID (Cloud Messaging > Certificats Web Push). */
    std::string vapidKey;
    std::string serviceWorkerPath = "/tnc-sw.js";
    std::string sdkVersion = "10.12.2";
    bool isComplete() const;
};

class TncFcmConfig {
public:
    using Data = std::map<std::string, std::string>;

    bool enabled = false;
    /** Sur le web seulement. */
    TncWebPushConfig web;
    /** Appelé quand l'utilisateur ouvre une notification du système : les données du push. */
    std::function<void(const Data&)> onOpen;
    std::string registerPath = "users/devices/register/";
    std::string unregisterPath = "users/devices/unregister/";
    std::map<std::string, std::string> headers;
    /** Des champs de plus dans l'enregistrement du jeton. */
    std::map<std::string, std::string> extra;
    TncForeground foreground = TncForeground::IGNORE_;
    bool showNotification = true;
    std::string titleKey = "title", bodyKey = "body", defaultTitle;
    std::string channelId = "tnc_default", channelName;
    /** L'icône (Android) ; rien : celle de l'application. */
    std::optional<int> smallIcon;
    int maxRegisterRetries = 5;
    std::int64_t retryDelayMs = 5'000;
    /** Faux : ce push est ignoré. */
    std::function<bool(const Data&)> accept;
    /** Une notification à soi ; rien : ne rien montrer. */
    std::function<std::optional<TncNotice>(const Data&)> notice;
    /** Une autre façon de faire un signal avec les données d'un push. */
    std::function<std::shared_ptr<TncSignalGb>(const Data&)> toNotif;
};

/** Les réglages de [Tnc], donnés à `TModeler::start().notifications([](TncConfig& c) { … })`. */
class TncConfig {
public:
    /** L'hôte du serveur : `https://api.example.com`. */
    std::string host;
    /** Reconnecte de lui-même le dernier utilisateur dès que TModeler démarre. */
    bool autoResume = false;
    bool dedupe = true;
    std::string logTag = "Tnc";
    /** Trouve l'id serveur dans l'objet donné à `Tnc::connect` ; sans elle : un nombre, un texte, un modèle, ou un dictionnaire qui a « id ». */
    std::function<std::optional<std::int64_t>(const std::any& user)> userId;
    TncWebSocketConfig ws;
    TncFcmConfig fcm;

    void websocket(const std::function<void(TncWebSocketConfig&)>& block = nullptr) { ws.enabled = true; if (block) block(ws); }
    void push(const std::function<void(TncFcmConfig&)>& block = nullptr) { fcm.enabled = true; if (block) block(fcm); }
    void observer(std::shared_ptr<TncObserver> one) { _observers.push_back(std::move(one)); }
    const std::vector<std::shared_ptr<TncObserver>>& observers() const { return _observers; }

    /** L'adresse de la WebSocket de cet utilisateur ; rien sans hôte. */
    std::optional<std::string> wsUrl(std::int64_t userId) const;
    std::optional<std::string> httpUrl(const std::string& path) const;

private:
    std::string baseHost() const;
    std::vector<std::shared_ptr<TncObserver>> _observers;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::notifs {
    using ::ai::tambo::tmodeler::TncChannel;
    using ::ai::tambo::tmodeler::TncConfig;
    using ::ai::tambo::tmodeler::TncFcmConfig;
    using ::ai::tambo::tmodeler::TncForeground;
    using ::ai::tambo::tmodeler::TncNotice;
    using ::ai::tambo::tmodeler::TncObserver;
    using ::ai::tambo::tmodeler::TncState;
    using ::ai::tambo::tmodeler::TncWebPushConfig;
    using ::ai::tambo::tmodeler::TncWebSocketConfig;
}
