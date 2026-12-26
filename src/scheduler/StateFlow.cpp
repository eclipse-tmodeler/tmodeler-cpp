/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "scheduler/StateFlow.h"

#include <algorithm>
#include <exception>

#include "core/Log.h"

namespace ai::tambo::tmodeler {

void Tcollector::tell() {
    std::unique_lock<std::mutex> lock(_mutex);
    _again = true;
    if (_running) return;
    _running = true;
    while (_again && !_stopped) {
        _again = false;
        lock.unlock();
        try { _read(); }
        catch (const std::exception& e) { Log::tm(std::string("StateFlow : ") + e.what()); }
        catch (...) { Log::tm("StateFlow : erreur inconnue"); }
        lock.lock();
    }
    _running = false;
}

void TflowState::add(const std::shared_ptr<Tcollector>& one) {
    const std::lock_guard<std::mutex> lock(mutex);
    _collectors.push_back(one);
}

void TflowState::tell() {
    std::vector<std::shared_ptr<Tcollector>> all;
    {
        const std::lock_guard<std::mutex> lock(mutex);
        _collectors.erase(std::remove_if(_collectors.begin(), _collectors.end(), [](const auto& c) { return c->isStopped(); }), _collectors.end());
        all = _collectors;
    }
    for (const auto& one : all) one->tell();
}

} // namespace ai::tambo::tmodeler
