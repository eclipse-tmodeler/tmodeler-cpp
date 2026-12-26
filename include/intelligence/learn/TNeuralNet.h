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
 * 5. Un réseau de neurones : des formes qu'une droite ne sépare pas (le « ou exclusif », par exemple).
 *
 *     TNeuralNet net([](TNeuralNet& n) { n.layers = { 2, 4, 1 }; });
 *     net.train(xorData);
 *     const auto p = net.predict({ 1.0, 0.0 });
 */
class TNeuralNet {
public:
    explicit TNeuralNet(const std::function<void(TNeuralNet&)>& block = nullptr) { if (block) block(*this); }
    /** La taille de chaque couche, l'entrée comprise. */
    std::vector<int> layers{ 2, 4, 1 };
    TActivation activation = TActivation::SIGMOID;
    double learningRate = 0.1;
    int epochs = 1000;
    /** Ce que le moteur a appris. */
    std::any state;

    bool available() const;
    TReport train(const TDataset& data);
    std::optional<TPrediction> predict(const std::vector<double>& x);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TNeuralNet;
}
