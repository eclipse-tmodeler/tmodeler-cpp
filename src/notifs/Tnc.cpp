/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "notifs/Tnc.h"
#include <algorithm>
#include <stdexcept>
#include "core/Json.h"
#include "extension/synchronization/TSyncEngine.h"
#include "modeler/TModeler.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace {

const char* const KEY_USER = "user_id";

/** Un texte qui n'est qu'un nombre entier. */
std::optional<std::int64_t> number(const std::string& text) {
    try {
        std::size_t read = 0;
        const std::int64_t v = std::stoll(text, &read);
        if (read == text.size()) return v;
    }
    catch (const std::exception&) {}                        // pas un nombre, ou trop grand
    return std::nullopt;
}

template <class V>
void take(const std::any& user, std::optional<std::int64_t>& id) {
    if (const V* v = std::any_cast<V>(&user)) id = static_cast<std::int64_t>(*v);
}

} // namespace

/** Ce que le moteur voit de [Tnc]. */
class Tnc::Host : public TncHost {
public:
    explicit Host(Tnc& me) : _me(me) {}
    TncConfig& config() override { return _me.rules(); }
    TncPlatform& platform() override { return *_me.device(); }
    std::optional<std::int64_t> userId() override {
        if (const auto id = Tnc::userId()) return id;
        const auto kept = platform().store().get(KEY_USER);
        return kept ? number(*kept) : std::nullopt;
    }
    void setState(TncChannel channel, TncState state, const std::string& detail) override { _me.setState(channel, state, detail); }
    void deliver(const std::shared_ptr<TncSignalGb>& notif, TncChannel source) override { if (notif) _me.deliver(notif, source); }
    void pushTokenChanged(const std::string& token) override {
        {
            std::lock_guard<std::mutex> g(_me._lock);
            _me._pushToken = token;
        }
        _me.tell([&](TncObserver& o) { o.onPushToken(token); });
    }
    void log(const std::string& message) override { _me.log(message); }

private:
    Tnc& _me;
};

Tnc::Tnc() : _host(std::make_unique<Host>(*this)) {}

Tnc& Tnc::getInstance() {
    static Tnc* one = new Tnc();
    return *one;
}

// ---------------------------------------------------------------- ce qu'on règle

Tnc& Tnc::config(const std::function<void(TncConfig&)>& block) {
    Tnc& me = getInstance();
    const TncConfig& now = me.rules(block);
    {
        std::lock_guard<std::mutex> g(me._lock);
        me._observers.insert(me._observers.end(), now.observers().begin(), now.observers().end());
    }
    me.log("configuré host=" + now.host + " websocket=" + (now.ws.enabled ? "true" : "false") + " fcm=" + (now.fcm.enabled ? "true" : "false"));
    return me;
}

std::shared_ptr<TncPlatform> Tnc::device() {
    std::lock_guard<std::mutex> g(_lock);
    if (!_platform) _platform = tncPlatform();
    return _platform;
}

Tnc& Tnc::platform(std::shared_ptr<TncPlatform> platform) {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    me._platform = std::move(platform);
    return me;
}

Tnc& Tnc::engine(std::shared_ptr<TncDeepBase> deep) {
    Tnc& me = getInstance();
    me.give(std::move(deep));
    me.resumeIfReady();
    return me;
}

std::shared_ptr<TncDeepBase> Tnc::deep() { return attached(TModeler::getInstance().syncEngine().tncDeep, *_host); }

// ---------------------------------------------------------------- l'utilisateur

std::optional<std::int64_t> Tnc::idOf(const std::any& user) {
    std::optional<std::int64_t> id;
    take<int>(user, id);
    take<unsigned>(user, id);
    take<long>(user, id);
    take<unsigned long>(user, id);
    take<long long>(user, id);
    take<unsigned long long>(user, id);
    take<double>(user, id);
    if (id) return id;
    if (const auto* text = std::any_cast<std::string>(&user)) return number(*text);
    if (const auto* text = std::any_cast<const char*>(&user)) return number(*text ? *text : "");
    if (const auto* all = std::any_cast<std::map<std::string, std::string>>(&user)) {
        for (const char* key : { "id", "id_" }) if (const auto it = all->find(key); it != all->end()) return number(it->second);
    }
    if (const auto* json = std::any_cast<Json>(&user); json && json->is_object()) {
        for (const char* key : { "id", "id_" }) {
            const auto it = json->find(key);
            if (it == json->end()) continue;
            if (it->is_number()) return it->get<std::int64_t>();
            return it->is_string() ? number(it->get<std::string>()) : std::nullopt;
        }
    }
    return std::nullopt;
}

Tnc& Tnc::connected(const std::any& user, std::optional<std::int64_t> id) {
    if (const auto& find = rules().userId) id = find(user);
    if (id) start(user, *id);
    else log("connect ignoré : id serveur introuvable pour cet utilisateur");
    return *this;
}

void Tnc::start(const std::any& user, std::int64_t id) {
    const auto engine = deep();
    if (!engine->available()) return log("aucun moteur de notification instantanée (TBridge requis) : connect ignoré");
    const bool alive = engine->isAlive();
    bool other = false;
    {
        std::lock_guard<std::mutex> g(_lock);
        if (_userId == id && alive) {
            if (user.has_value()) _user = user;
            return;
        }
        other = _userId && _userId != id;
    }
    if (other) engine->stop(true);
    {
        std::lock_guard<std::mutex> g(_lock);
        _user = user;
        _userId = id;
    }
    device()->store().put(KEY_USER, std::to_string(id));
    tell([&](TncObserver& o) { o.onUserChanged(user, id); });
    log("utilisateur connecté id=" + std::to_string(id));
    engine->start(id);
}

Tnc& Tnc::disconnect() {
    Tnc& me = getInstance();
    const auto engine = me.deep();
    if (engine->available()) engine->stop(true);
    {
        std::lock_guard<std::mutex> g(me._lock);
        me._user.reset();
        me._userId.reset();
    }
    me.device()->store().put(KEY_USER, std::nullopt);
    me.tell([](TncObserver& o) { o.onUserChanged({}, std::nullopt); });
    me.log("utilisateur déconnecté");
    return me;
}

Tnc& Tnc::resume() {
    Tnc& me = getInstance();
    const auto kept = me.device()->store().get(KEY_USER);
    const auto id = kept ? number(*kept) : std::nullopt;
    if (id && !userId()) me.start({}, *id);
    return me;
}

void Tnc::resumeIfReady() {
    if (rules().autoResume && !userId() && deep()->available()) resume();
}

std::any Tnc::user() {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    return me._user;
}

std::optional<std::int64_t> Tnc::userId() {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    return me._userId;
}

// ---------------------------------------------------------------- écouter

TncSubscription Tnc::add(std::shared_ptr<Listener> one) {
    {
        std::lock_guard<std::mutex> g(_lock);
        _listeners.push_back(one);
    }
    return TncSubscription([this, one] {
        std::lock_guard<std::mutex> g(_lock);
        _listeners.erase(std::remove(_listeners.begin(), _listeners.end(), one), _listeners.end());
    });
}

TncSubscription Tnc::listen(std::vector<TmsGb> tms, OnModel notify) {
    return getInstance().add(std::make_shared<Listener>(Listener{ std::move(tms), std::move(notify), nullptr }));
}

TncSubscription Tnc::listenAll(OnAny notify) { return getInstance().add(std::make_shared<Listener>(Listener{ {}, nullptr, std::move(notify) })); }

TncSubscription Tnc::observe(std::shared_ptr<TncObserver> observer) {
    Tnc& me = getInstance();
    {
        std::lock_guard<std::mutex> g(me._lock);
        me._observers.push_back(observer);
    }
    return TncSubscription([&me, observer] {
        std::lock_guard<std::mutex> g(me._lock);
        const auto it = std::find(me._observers.begin(), me._observers.end(), observer);
        if (it != me._observers.end()) me._observers.erase(it);
    });
}

void Tnc::tell(const std::function<void(TncObserver&)>& what) {
    std::vector<std::shared_ptr<TncObserver>> all;
    {
        std::lock_guard<std::mutex> g(_lock);
        all = _observers;
    }
    for (const auto& one : all) {
        try { what(*one); }
        catch (const std::exception& e) { log(std::string("observateur en erreur : ") + e.what()); }
    }
}

void Tnc::deliver(const std::shared_ptr<TncSignalGb>& notif, TncChannel source) {
    tell([&](TncObserver& o) { o.onNotif(*notif, source); });
    TGate::back([this, notif] { dispatch(*notif); });
}

void Tnc::dispatch(TncSignalGb& notif) {
    std::vector<std::shared_ptr<Listener>> all;
    {
        std::lock_guard<std::mutex> g(_lock);
        all = _listeners;
    }
    bool matched = false;
    for (const auto& one : all) {
        try {
            if (one->onAny) {
                one->onAny(notif);
                matched = true;
            }
            for (const TmsGb& tms : one->tms) {
                if (!notif.of(tms)) continue;
                matched = true;
                if (one->onModel) one->onModel(tms, notif);
            }
        }
        catch (const std::exception& e) { log(std::string("écouteur en erreur : ") + e.what()); }
    }
    if (!matched) log("signal " + (notif.isServed() ? std::to_string(notif.id.get()) : std::string("sans id")) + " ignoré (aucun écouteur)");
}

// ---------------------------------------------------------------- les canaux

void Tnc::setState(TncChannel channel, TncState state, const std::string& detail) {
    {
        std::lock_guard<std::mutex> g(_lock);
        (channel == TncChannel::WEBSOCKET ? _websocket : _push) = state;
    }
    log(name(channel) + " -> " + name(state) + (detail.empty() ? "" : " (" + detail + ")"));
    tell([&](TncObserver& o) { o.onConnectionChanged(channel, state, detail); });
}

TncState Tnc::websocketState() {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    return me._websocket;
}

TncState Tnc::pushState() {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    return me._push;
}

std::string Tnc::pushToken() {
    Tnc& me = getInstance();
    std::lock_guard<std::mutex> g(me._lock);
    return me._pushToken;
}

void Tnc::reconnect() { if (userId()) getInstance().deep()->reconnect(); }
void Tnc::onPushToken(const std::string& token) { getInstance().deep()->onPushToken(token); }
void Tnc::onPushMessage(const std::map<std::string, std::string>& data) { getInstance().deep()->onPushMessage(data); }

void Tnc::log(const std::string& message) { device()->log(rules().logTag, message); }

} // namespace ai::tambo::tmodeler
