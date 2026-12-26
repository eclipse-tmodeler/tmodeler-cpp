/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "feature/TBand.h"
#include <algorithm>
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include "modeler/TApp.h"
#include "scheduler/TGateDispatcher.h"

namespace ai::tambo::tmodeler {

std::atomic<int> TBand::total{ 6 };

namespace {

/** Un fil qui attend sa place, ou ce qu'il faudra faire quand elle arrive. */
struct Waiter { const TApp* app; bool go = false; std::function<void()> then; };

struct Band {
    std::mutex lock;
    std::condition_variable wake;
    std::map<const TApp*, int> running;
    std::list<std::shared_ptr<Waiter>> waiting;

    static long long weight(const TApp* app) { return app ? app->bandwidth() : 1; }

    int share(const TApp* app) const {
        std::set<const TApp*> active;
        for (const auto& [a, n] : running) if (n > 0) active.insert(a);
        for (const auto& w : waiting) active.insert(w->app);
        long long sum = 0;
        for (const TApp* a : active) sum += weight(a);
        sum = std::max(1LL, sum);
        return std::max(1, static_cast<int>((2LL * TBand::total * weight(app) + sum) / (2LL * sum)));
    }

    bool canRun(const TApp* app) const {
        int all = 0;
        for (const auto& [a, n] : running) all += n;
        const auto mine = running.find(app);
        return all < TBand::total && (mine == running.end() ? 0 : mine->second) < share(app);
    }

    /** Prend une place ; s'il n'y en a pas, rend celui qui l'attend maintenant à la fin de la file. */
    std::shared_ptr<Waiter> enter(const TApp* app) {
        if (waiting.empty() && canRun(app)) {
            ++running[app];
            return nullptr;
        }
        waiting.push_back(std::make_shared<Waiter>(Waiter{ app, false, nullptr }));
        return waiting.back();
    }

    /** Réveille, dans l'ordre d'arrivée, ceux qui peuvent maintenant passer. */
    void next() {
        for (auto w = waiting.begin(); w != waiting.end();) {
            if (!canRun((*w)->app)) { ++w; continue; }
            ++running[(*w)->app];
            (*w)->go = true;
            if ((*w)->then) TGateDispatcher::io(std::move((*w)->then));
            w = waiting.erase(w);
        }
        wake.notify_all();
    }
};

Band& band() {
    static Band* one = new Band();
    return *one;
}

} // namespace

void TBand::acquire(const TApp* app) {
    Band& b = band();
    std::unique_lock<std::mutex> g(b.lock);
    if (const auto mine = b.enter(app)) b.wake.wait(g, [&] { return mine->go; });
}

void TBand::acquire(const TApp* app, std::function<void()> go) {
    {
        Band& b = band();
        std::lock_guard<std::mutex> g(b.lock);
        if (const auto mine = b.enter(app)) { mine->then = std::move(go); return; }
    }
    go();
}

void TBand::release(const TApp* app) {
    Band& b = band();
    std::lock_guard<std::mutex> g(b.lock);
    int& n = b.running[app];
    n = std::max(0, n - 1);
    b.next();
}

void TBand::rebalance() {
    Band& b = band();
    std::lock_guard<std::mutex> g(b.lock);
    b.next();
}

} // namespace ai::tambo::tmodeler
