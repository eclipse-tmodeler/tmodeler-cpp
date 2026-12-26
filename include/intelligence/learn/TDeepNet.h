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

/** Une couche d'un réseau profond. */
struct TLayer {
    int size = 0;
    TActivation activation = TActivation::RELU;
    double dropout = 0.0;
};

/**
 * 6. L'apprentissage profond : un réseau profond, entraîné sur de vraies données.
 *
 *     TDeepNet net([](TDeepNet& n) { n.input = 784; n.layer(128); n.layer(64); n.layer(10, TActivation::SOFTMAX); });
 *     const auto [learn, check] = data.split(0.8);
 *     net.train(learn);
 *     const auto good = net.evaluate(check).accuracy;
 */
class TDeepNet {
public:
    explicit TDeepNet(const std::function<void(TDeepNet&)>& block = nullptr) { if (block) block(*this); }
    /** La taille d'une entrée. */
    int input = 0;
    std::vector<TLayer> layers;
    double learningRate = 0.001;
    int epochs = 10;
    int batchSize = 32;
    /** Ce que le moteur a appris. */
    std::any state;

    /** Ajoute une couche. */
    void layer(int size, TActivation activation = TActivation::RELU, double dropout = 0.0) { layers.push_back({ size, activation, dropout }); }
    bool available() const;
    TReport train(const TDataset& data);
    TReport evaluate(const TDataset& data);
    std::optional<TPrediction> predict(const std::vector<double>& x);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TDeepNet;
    using ::ai::tambo::tmodeler::TLayer;
}
