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

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../../field/base/Trule.h"

namespace ai::tambo::tmodeler {

/** Des champs qui, pris ensemble, ne se répètent pas ; [names] : leurs noms, lus une fois sur un objet neuf. */
struct Tunique { std::function<std::vector<std::string>()> names; };

/** Les règles d'un modèle entier : celles qui parlent de plusieurs champs à la fois. */
class TmsRules {
public:
    struct All { std::vector<Trule> checks; std::vector<Tunique> uniques; };

    void check(Trule rule) { change([&](All& all) { all.checks.push_back(std::move(rule)); }); }
    void unique(Tunique group) { change([&](All& all) { all.uniques.push_back(std::move(group)); }); }

    bool empty() const { return !_any.load(std::memory_order_acquire); }
    std::shared_ptr<const All> all() const { std::lock_guard<std::mutex> g(_lock); return _all; }

private:
    /** Un enregistrement en cours garde les règles qu'il a commencé à vérifier. */
    template <class F>
    void change(F&& f) {
        std::lock_guard<std::mutex> g(_lock);
        auto next = std::make_shared<All>(*_all);
        f(*next);
        _all = next;
        _any.store(true, std::memory_order_release);
    }
    mutable std::mutex _lock;
    std::shared_ptr<const All> _all = std::make_shared<const All>();
    std::atomic<bool> _any{ false };
};

} // namespace ai::tambo::tmodeler
