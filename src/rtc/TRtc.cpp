/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "rtc/TRtc.h"
#include <algorithm>
#include "core/Log.h"
#include "extension/synchronization/TSyncEngine.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

namespace {
const TRtcReply ABSENT{ false, "", "pas disponible dans cette version" };
}

void TRtcDeepBase::call(const std::string&, const std::map<std::string, std::string>&, const std::function<void(const TRtcReply&)>& reply) {
    if (reply) reply(ABSENT);
}

TRtc& TRtc::getInstance() {
    static TRtc* one = new TRtc();
    return *one;
}

std::shared_ptr<TRtcDeepBase> TRtc::deep() { return attached<TRtcHost>(TModeler::getInstance().syncEngine().rtcDeep, *this); }

TRtc& TRtc::config(const std::function<void(TRtcConfig&)>& block) {
    getInstance().rules(block);
    return getInstance();
}

TRtc& TRtc::open(const std::any& context, const std::shared_ptr<TServerConfigBase>& server) {
    TRtc& one = getInstance();
    one.deep()->open(context, server);
    return one;
}

bool TRtc::available() { return getInstance().deep()->available(); }

void TRtc::call(const std::string& action, const std::map<std::string, std::string>& args, const Reply& reply) {
    const auto d = getInstance().deep();
    if (d->available()) d->call(action, args, reply);
    else if (reply) reply(ABSENT);
}

TRtcSubscription TRtc::listen(Listener onEvent) {
    TRtc& one = getInstance();
    const auto mine = std::make_shared<Listener>(std::move(onEvent));
    {
        std::lock_guard<std::mutex> g(one._lock);
        one._listeners.push_back(mine);
    }
    one.deep();                                             // branche le moteur : c'est lui qui écoute le serveur
    return TRtcSubscription([&one, mine] {
        std::lock_guard<std::mutex> g(one._lock);
        one._listeners.erase(std::remove(one._listeners.begin(), one._listeners.end(), mine), one._listeners.end());
    });
}

void TRtc::deliver(const TRtcEvent& event) {
    std::vector<std::shared_ptr<Listener>> all;
    {
        std::lock_guard<std::mutex> g(_lock);
        all = _listeners;
    }
    for (const auto& l : all) {
        try { (*l)(event); }
        catch (const std::exception& e) { Log::tm(std::string("TRtc : ") + e.what()); }
    }
}

void TRtc::log(const std::string& message) { Log::d("TRtc: " + message); }

} // namespace ai::tambo::tmodeler
