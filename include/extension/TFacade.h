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

#include <functional>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

/**
 * Ce que partagent les façades (`Tnc`, `TRtc`, `TAgent`…) : leurs réglages, et le moteur qui fait le travail, relié une seule fois.
 * Des réglages remplacés restent en vie, parce que le moteur peut être en train de les lire sur un autre fil.
 */
template <class Config, class Deep>
class TFacade {
protected:
    TFacade() = default;
    ~TFacade() = default;
    TFacade(const TFacade&) = delete;
    TFacade& operator=(const TFacade&) = delete;

    Config& rules() const {
        std::lock_guard<std::mutex> g(_lock);
        return *_rules.back();
    }
    /** De nouveaux réglages, écrits par ce bloc. */
    Config& rules(const std::function<void(Config&)>& block) {
        auto next = std::make_unique<Config>();
        if (block) block(*next);
        std::lock_guard<std::mutex> g(_lock);
        _rules.push_back(std::move(next));
        return *_rules.back();
    }
    /** Ce moteur au lieu de celui de TModeler ; `nullptr` : de nouveau celui-là. */
    void give(std::shared_ptr<Deep> deep) {
        std::lock_guard<std::mutex> g(_lock);
        _given = std::move(deep);
    }
    /** Le moteur donné, sinon [usual] ; il reçoit [host] la première fois. */
    template <class Host>
    std::shared_ptr<Deep> attached(const std::shared_ptr<Deep>& usual, Host& host) {
        std::shared_ptr<Deep> now;
        {
            std::lock_guard<std::mutex> g(_lock);
            now = _given ? _given : usual;
            if (_attached == now) return now;
            _attached = now;
        }
        now->attach(host);
        return now;
    }

    mutable std::mutex _lock;

private:
    static std::vector<std::unique_ptr<Config>> first() {
        std::vector<std::unique_ptr<Config>> all;
        all.push_back(std::make_unique<Config>());
        return all;
    }
    std::vector<std::unique_ptr<Config>> _rules = first();
    std::shared_ptr<Deep> _given, _attached;
};

} // namespace ai::tambo::tmodeler
