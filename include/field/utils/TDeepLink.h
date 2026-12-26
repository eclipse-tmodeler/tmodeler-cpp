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

#include <limits>

namespace ai::tambo::tmodeler {

/**
 * Jusqu'où suivre les liens (ModelField, ListField). [defaultDepth] vaut pour toute l'application : sans limite, sauf réglage au
 * démarrage. [limited] borne un moment précis (0 = aucun lien, 1 = les liens directs…). La profondeur est comptée par fil :
 * chaque lien suivi pour charger un objet compte un niveau.
 */
class TDeepLink {
public:
    static constexpr int UNLIMITED = std::numeric_limits<int>::max();
    static int defaultDepth();
    static void defaultDepth(int depth);
    static bool canDescend() { return left() > 0; }
    /** Combien de niveaux ce fil peut encore descendre. */
    static int left();

    template <class F>
    static auto descend(F&& block) { Step s; return block(); }
    /** Le même, quand il ne reste que [left] niveaux à partir d'ici : ce qu'avait noté l'objet dont on suit le lien. */
    template <class F>
    static auto descend(int left, F&& block) { Limit l(left >= UNLIMITED - depth() ? UNLIMITED : depth() + left); Step s; return block(); }
    /** Limite la profondeur pendant [block], puis remet la limite d'avant. */
    template <class F>
    static auto limited(int depth, F&& block) { Limit l(depth); return block(); }

private:
    static int depth();
    struct Step { Step(); ~Step(); Step(const Step&) = delete; Step& operator=(const Step&) = delete; };
    struct Limit { explicit Limit(int depth); ~Limit(); Limit(const Limit&) = delete; Limit& operator=(const Limit&) = delete; int before; };
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils {
    using ::ai::tambo::tmodeler::TDeepLink;
}
