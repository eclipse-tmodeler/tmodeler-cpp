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
 * 4. Un neurone : deux classes qu'une droite sépare.
 *
 *     TNeuron n([](TNeuron& it) { it.inputs = 2; });
 *     n.train(TDataset({ { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } }, { 0, 0, 0, 1 }));
 *     const auto p = n.predict({ 1.0, 1.0 });
 */
class TNeuron {
public:
    explicit TNeuron(const std::function<void(TNeuron&)>& block = nullptr) { if (block) block(*this); }
    int inputs = 2;
    TActivation activation = TActivation::SIGMOID;
    double learningRate = 0.1;
    int epochs = 100;
    /** Appris, écrits par le moteur. */
    std::vector<double> weights;
    double bias = 0.0;
    std::any state;

    bool available() const;
    TReport train(const TDataset& data);
    std::optional<TPrediction> predict(const std::vector<double>& x);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TNeuron;
}
