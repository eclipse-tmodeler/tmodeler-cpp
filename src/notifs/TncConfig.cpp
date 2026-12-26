/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "notifs/TncConfig.h"
#include <algorithm>
#include <cctype>
#include <map>
#include <mutex>
#include "core/Log.h"
#include "notifs/TncPlatform.h"

namespace ai::tambo::tmodeler {

std::string name(TncChannel channel) { return channel == TncChannel::WEBSOCKET ? "WEBSOCKET" : "FCM"; }

std::string name(TncState state) {
    switch (state) {
        case TncState::IDLE: return "IDLE";
        case TncState::CONNECTING: return "CONNECTING";
        case TncState::CONNECTED: return "CONNECTED";
        case TncState::RECONNECTING: return "RECONNECTING";
        case TncState::DISCONNECTED: return "DISCONNECTED";
        case TncState::ERROR_: break;
    }
    return "ERROR";
}

namespace {

bool blank(const std::string& s) { return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isspace(c); }); }
bool starts(const std::string& s, const std::string& with) { return s.compare(0, with.size(), with) == 0; }
std::string withoutSlash(const std::string& path) {
    const std::size_t from = path.find_first_not_of('/');
    return from == std::string::npos ? "" : path.substr(from);
}

} // namespace

bool TncWebPushConfig::isComplete() const {
    return !blank(apiKey) && !blank(projectId) && !blank(messagingSenderId) && !blank(appId) && !blank(vapidKey);
}

std::string TncConfig::baseHost() const {
    const std::size_t from = host.find_first_not_of(" \t\r\n"), to = host.find_last_not_of(" \t\r\n/");
    return from == std::string::npos || to == std::string::npos || to < from ? "" : host.substr(from, to - from + 1);
}

std::optional<std::string> TncConfig::wsUrl(std::int64_t userId) const {
    std::string url = ws.url;
    if (url.empty()) {
        const std::string base = baseHost();
        if (base.empty()) return std::nullopt;
        url = base + "/" + withoutSlash(ws.path);
    }
    const std::string place = "{userId}";
    for (std::size_t at = url.find(place); at != std::string::npos; at = url.find(place, at)) url.replace(at, place.size(), std::to_string(userId));
    if (starts(url, "https://")) return "wss://" + url.substr(8);
    if (starts(url, "http://")) return "ws://" + url.substr(7);
    return starts(url, "ws://") || starts(url, "wss://") ? url : "wss://" + url;
}

std::optional<std::string> TncConfig::httpUrl(const std::string& path) const {
    const std::string base = baseHost();
    if (base.empty()) return std::nullopt;
    return base + "/" + withoutSlash(path);
}

// ---------------------------------------------------------------- l'appareil par défaut

namespace {

class MemoryStore : public TncStore {
public:
    std::optional<std::string> get(const std::string& key) override {
        std::lock_guard<std::mutex> g(_lock);
        const auto it = _all.find(key);
        return it == _all.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    void put(const std::string& key, const std::optional<std::string>& value) override {
        std::lock_guard<std::mutex> g(_lock);
        if (value) _all[key] = *value;
        else _all.erase(key);
    }

private:
    std::mutex _lock;
    std::map<std::string, std::string> _all;
};

class PlainPlatform : public TncPlatform {
public:
    TncStore& store() override { return _store; }
    std::string name() const override { return "cpp"; }
    std::string appId() const override { return "cpp"; }
    void log(const std::string& tag, const std::string& message) override { Log::d("[" + tag + "] " + message); }
    std::shared_ptr<TncSocket> openSocket(const std::string&, std::int64_t, const Headers&, std::shared_ptr<TncSocketListener>) override { return nullptr; }
    void post(const std::string&, const std::string&, const Headers&, std::function<void(int)> onDone) override { if (onDone) onDone(-1); }
    void fetchPushToken(const TncFcmConfig&, const OnToken& onResult) override { onResult("", "push non supporté sur cet appareil"); }
    void showNotification(const TncNotice& notice, const TncFcmConfig&) override { Log::d("[Tnc] " + notice.title + " : " + notice.body); }

private:
    MemoryStore _store;
};

} // namespace

std::shared_ptr<TncPlatform> tncPlatform() { return std::make_shared<PlainPlatform>(); }

} // namespace ai::tambo::tmodeler
