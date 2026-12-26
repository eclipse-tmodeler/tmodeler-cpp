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
#include <mutex>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "../extension/TFacade.h"
#include "../extension/synchronization/core/TncDeepBase.h"
#include "../ms/TmsGb.h"
#include "TncConfig.h"
#include "TncPlatform.h"
#include "TncSignal.h"

namespace ai::tambo::tmodeler {

/** Ce que rend une écoute : `cancel()` l'arrête. */
class TncSubscription {
public:
    explicit TncSubscription(std::function<void()> onCancel = nullptr) : _cancel(std::move(onCancel)) {}
    void cancel() const { if (_cancel) _cancel(); }

private:
    std::function<void()> _cancel;
};

/**
 * Les notifications instantanées de TModeler.
 *
 *     TModeler::start().synchronization(TBridge::start()).notifications([](TncConfig& c) {
 *         c.host = "https://api.example.com";
 *         c.websocket();
 *     });
 *     Tnc::connect(user);                                          // n'importe quand : « voici le nouvel utilisateur »
 *     auto ear = Tnc::listen({ Message::tms }, [](const TmsGb& tms, TncSignalGb& notif) { … });
 *     Tnc::disconnect();
 *
 * `Tnc` porte ce que l'application utilise : réglages, utilisateur, écoute, observateurs, état. La politique de connexion (WebSocket,
 * reconnexion, protocole, jeton push, dédoublonnage) est dans le moteur de synchronisation (`TSyncEngine::tncDeep`), ou dans celui de
 * [engine]. Tous les canaux arrivent aux mêmes écoutes.
 */
class Tnc : private TFacade<TncConfig, TncDeepBase> {
public:
    using OnModel = std::function<void(const TmsGb& tms, TncSignalGb& notif)>;
    using OnAny = std::function<void(TncSignalGb& notif)>;

    static Tnc& getInstance();
    static Tnc& config(const std::function<void(TncConfig&)>& block);

    // ------------------------------------------------------------ l'utilisateur
    /** Annonce l'utilisateur connecté : son id, son objet, ou ce que [TncConfig::userId] sait lire. L'annoncer deux fois ne change rien. */
    static Tnc& connect(std::int64_t userId) { return getInstance().connected(userId, userId); }
    template <class T, std::enable_if_t<std::is_base_of_v<TBaseModel, T>, int> = 0>
    static Tnc& connect(const T& user) { return getInstance().connected(user, user.isServed() ? std::optional<std::int64_t>(user.id.get()) : std::nullopt); }
    static Tnc& connect(const std::any& user) { return getInstance().connected(user, idOf(user)); }
    static Tnc& disconnect();
    /** Reprend le dernier utilisateur connu, sans son objet. */
    static Tnc& resume();
    /** Ce qui a été donné à [connect] ; vide après [resume], ou si personne n'est connecté. */
    static std::any user();
    static std::optional<std::int64_t> userId();

    // ------------------------------------------------------------ écouter
    /** Les signaux de ces modèles, sur un fil de travail ; plusieurs écoutes par modèle sont possibles. */
    static TncSubscription listen(std::vector<TmsGb> tms, OnModel notify);
    static TncSubscription listen(const TmsGb& tms, OnModel notify) { return listen(std::vector<TmsGb>{ tms }, std::move(notify)); }
    /** Tous les signaux, quel que soit le modèle. */
    static TncSubscription listenAll(OnAny notify);
    static TncSubscription observe(std::shared_ptr<TncObserver> observer);

    // ------------------------------------------------------------ l'état des canaux
    static TncState websocketState();
    static TncState pushState();
    static bool isConnected() { return websocketState() == TncState::CONNECTED; }
    static std::string pushToken();
    /** Relance tout de suite la connexion. */
    static void reconnect();
    /** Un nouveau jeton d'appareil, et un message push : donnés par le service push de l'appareil. */
    static void onPushToken(const std::string& token);
    static void onPushMessage(const std::map<std::string, std::string>& data);

    // ------------------------------------------------------------ ce qu'on peut remplacer
    /** Un autre moteur que celui de la synchronisation ; `nullptr` : de nouveau celui-là. */
    static Tnc& engine(std::shared_ptr<TncDeepBase> deep);
    static Tnc& platform(std::shared_ptr<TncPlatform> platform);

private:
    friend class TModeler;
    class Host;
    struct Listener { std::vector<TmsGb> tms; OnModel onModel; OnAny onAny; };

    Tnc();
    ~Tnc() = delete;                                            // il vit autant que le programme

    /** Reprend le dernier utilisateur dès que TModeler et un moteur sont prêts, si les réglages le demandent. */
    void resumeIfReady();
    std::shared_ptr<TncDeepBase> deep();
    std::shared_ptr<TncPlatform> device();
    Tnc& connected(const std::any& user, std::optional<std::int64_t> id);
    void start(const std::any& user, std::int64_t id);
    static std::optional<std::int64_t> idOf(const std::any& user);
    TncSubscription add(std::shared_ptr<Listener> one);
    void setState(TncChannel channel, TncState state, const std::string& detail);
    void deliver(const std::shared_ptr<TncSignalGb>& notif, TncChannel source);
    void dispatch(TncSignalGb& notif);
    void tell(const std::function<void(TncObserver&)>& what);
    void log(const std::string& message);

    std::unique_ptr<TncHost> _host;
    std::shared_ptr<TncPlatform> _platform;
    std::vector<std::shared_ptr<Listener>> _listeners;
    std::vector<std::shared_ptr<TncObserver>> _observers;
    std::any _user;
    std::optional<std::int64_t> _userId;
    std::string _pushToken;
    TncState _websocket = TncState::IDLE, _push = TncState::IDLE;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::notifs {
    using ::ai::tambo::tmodeler::Tnc;
    using ::ai::tambo::tmodeler::TncSubscription;
}
