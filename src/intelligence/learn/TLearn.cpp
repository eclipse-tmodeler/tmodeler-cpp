/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <algorithm>
#include <stdexcept>
#include "extension/intelligence/TAiEngine.h"
#include "intelligence/learn/TClassifier.h"
#include "intelligence/learn/TDeepNet.h"
#include "intelligence/learn/TLearner.h"
#include "intelligence/learn/TNeuralNet.h"
#include "intelligence/learn/TNeuron.h"
#include "intelligence/learn/TRecommender.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

TDataset::TDataset(std::vector<std::vector<double>> entries, std::vector<double> outputs) : x(std::move(entries)), y(std::move(outputs)) {
    if (x.size() != y.size()) throw std::invalid_argument("TDataset : " + std::to_string(x.size()) + " entrées pour " + std::to_string(y.size()) + " sorties");
}

std::pair<TDataset, TDataset> TDataset::split(double ratio) const {
    const auto n = std::clamp<std::ptrdiff_t>(static_cast<std::ptrdiff_t>(static_cast<double>(size()) * ratio), 0, static_cast<std::ptrdiff_t>(size()));
    return { TDataset({ x.begin(), x.begin() + n }, { y.begin(), y.begin() + n }), TDataset({ x.begin() + n, x.end() }, { y.begin() + n, y.end() }) };
}

// Chaque outil passe son travail au moteur d'intelligence artificielle branché à ce moment-là.
namespace { TAiEngine& engine() { return TModeler::getInstance().aiEngine(); } }

bool TRecommender::available() const { return engine().recommenderDeep->available(); }
TReport TRecommender::fit(const std::vector<TInteraction>& interactions) { return engine().recommenderDeep->fit(*this, interactions); }
std::vector<TScore> TRecommender::recommend(std::int64_t userId, int count) { return engine().recommenderDeep->recommend(*this, userId, count); }

bool TClassifier::available() const { return engine().classifierDeep->available(); }
TReport TClassifier::train(const std::vector<TExample>& examples) { return engine().classifierDeep->train(*this, examples); }
std::optional<TPrediction> TClassifier::predict(const std::string& text) {
    auto found = engine().classifierDeep->predict(*this, text);
    return found && found->confidence >= threshold ? found : std::nullopt;
}

bool TLearner::available() const { return engine().learnerDeep->available(); }
TReport TLearner::fit(const TDataset& data) { return engine().learnerDeep->fit(*this, data); }
std::optional<double> TLearner::predict(const std::vector<double>& x) { return engine().learnerDeep->predict(*this, x); }

bool TNeuron::available() const { return engine().neuronDeep->available(); }
TReport TNeuron::train(const TDataset& data) { return engine().neuronDeep->train(*this, data); }
std::optional<TPrediction> TNeuron::predict(const std::vector<double>& x) { return engine().neuronDeep->predict(*this, x); }

bool TNeuralNet::available() const { return engine().neuralNetDeep->available(); }
TReport TNeuralNet::train(const TDataset& data) { return engine().neuralNetDeep->train(*this, data); }
std::optional<TPrediction> TNeuralNet::predict(const std::vector<double>& x) { return engine().neuralNetDeep->predict(*this, x); }

bool TDeepNet::available() const { return engine().deepNetDeep->available(); }
TReport TDeepNet::train(const TDataset& data) { return engine().deepNetDeep->train(*this, data); }
TReport TDeepNet::evaluate(const TDataset& data) { return engine().deepNetDeep->evaluate(*this, data); }
std::optional<TPrediction> TDeepNet::predict(const std::vector<double>& x) { return engine().deepNetDeep->predict(*this, x); }

} // namespace ai::tambo::tmodeler
