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
#include <functional>
#include <optional>
#include <vector>
#include "TLearnData.h"

namespace ai::tambo::tmodeler {

/**
 * 3. Un petit modèle qui apprend ses paramètres sur des exemples (régression).
 *
 *     TLearner m([](TLearner& l) { l.learningRate = 0.01; l.epochs = 500; });
 *     m.fit(TDataset(x, y));
 *     const auto y3 = m.predict({ 3.0 });                      // et m.params
 */
class TLearner {
public:
    explicit TLearner(const std::function<void(TLearner&)>& block = nullptr) { if (block) block(*this); }
    double learningRate = 0.01;
    int epochs = 500;
    /** Les paramètres appris, écrits par le moteur : les poids, puis le biais. */
    std::vector<double> params;
    /** Ce que le moteur a appris d'autre. */
    std::any state;

    bool available() const;
    TReport fit(const TDataset& data);
    std::optional<double> predict(const std::vector<double>& x);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TLearner;
}
