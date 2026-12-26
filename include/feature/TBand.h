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
#include <utility>

namespace ai::tambo::tmodeler {

class TApp;

/**
 * Partage de la bande passante (demandes au serveur en même temps) entre les applications, selon leur `bandwidth`.
 * Une application seule peut prendre toutes les places ; si d'autres sont actives, chacune en reçoit une part, au moins une.
 */
class TBand {
public:
    /** Le nombre de demandes au serveur en même temps, toutes applications réunies. */
    static std::atomic<int> total;

    /** Attend une place pour [app] (`nullptr` : aucune application). Chaque place prise se rend par [release]. */
    static void acquire(const TApp* app);
    /** La même place, sans faire attendre ce fil : [go] est appelé tout de suite, ou sur un fil de travail quand elle se libère. */
    static void acquire(const TApp* app, std::function<void()> go);
    static void release(const TApp* app);
    /** Appelé quand un `bandwidth` change : les parts sont recalculées. */
    static void rebalance();

    template <class F>
    static auto run(const TApp* app, F&& block) {
        const Place here(app);
        return block();
    }

private:
    struct Place {
        explicit Place(const TApp* app) : app(app) { acquire(app); }
        ~Place() { release(app); }
        Place(const Place&) = delete;
        Place& operator=(const Place&) = delete;
        const TApp* app;
    };
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::TBand;
}
