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
#include <vector>
#include "TLearnData.h"

namespace ai::tambo::tmodeler {

/**
 * 1. La recommandation, comme dans les réseaux sociaux : quoi proposer à cette personne.
 *
 *     TRecommender reco([](TRecommender& r) { r.factors = 16; });
 *     reco.fit({ { user.id, post.id }, … });
 *     for (const TScore& s : reco.recommend(user.id, 10)) …
 */
class TRecommender {
public:
    explicit TRecommender(const std::function<void(TRecommender&)>& block = nullptr) { if (block) block(*this); }
    /** La taille des vecteurs appris pour chaque personne et chaque objet. */
    int factors = 16;
    int epochs = 20;
    /** Ce que le moteur a appris. */
    std::any state;

    bool available() const;
    TReport fit(const std::vector<TInteraction>& interactions);
    std::vector<TScore> recommend(std::int64_t userId, int count = 10);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TRecommender;
}
