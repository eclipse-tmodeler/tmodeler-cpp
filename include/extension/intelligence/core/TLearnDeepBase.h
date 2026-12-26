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

#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../../../intelligence/learn/TLearnData.h"

namespace ai::tambo::tmodeler {

class TClassifier;
class TDeepNet;
class TLearner;
class TNeuralNet;
class TNeuron;
class TRecommender;

// Les parties profondes des outils d'apprentissage, inactives sans moteur. Chacune reçoit l'outil lui-même, et range ce qu'elle a appris
// (poids, index…) dans son champ `state`.

/** 1. La recommandation : quoi proposer à cette personne. */
class TRecommenderDeepBase {
public:
    virtual ~TRecommenderDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport fit(TRecommender& /*tool*/, const std::vector<TInteraction>& /*interactions*/) { return TReport::unavailable(); }
    virtual std::vector<TScore> recommend(TRecommender& /*tool*/, std::int64_t /*userId*/, int /*count*/) { return {}; }
};

/** 2. Le classement d'un texte : la catégorie d'un message. */
class TClassifierDeepBase {
public:
    virtual ~TClassifierDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport train(TClassifier& /*tool*/, const std::vector<TExample>& /*examples*/) { return TReport::unavailable(); }
    virtual std::optional<TPrediction> predict(TClassifier& /*tool*/, const std::string& /*text*/) { return std::nullopt; }
};

/** 3. Un petit modèle qui apprend ses paramètres sur des exemples. */
class TLearnerDeepBase {
public:
    virtual ~TLearnerDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport fit(TLearner& /*tool*/, const TDataset& /*data*/) { return TReport::unavailable(); }
    virtual std::optional<double> predict(TLearner& /*tool*/, const std::vector<double>& /*x*/) { return std::nullopt; }
};

/** 4. Un neurone : deux classes qu'une droite sépare. */
class TNeuronDeepBase {
public:
    virtual ~TNeuronDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport train(TNeuron& /*tool*/, const TDataset& /*data*/) { return TReport::unavailable(); }
    virtual std::optional<TPrediction> predict(TNeuron& /*tool*/, const std::vector<double>& /*x*/) { return std::nullopt; }
};

/** 5. Un réseau de neurones : des formes qu'une droite ne sépare pas. */
class TNeuralNetDeepBase {
public:
    virtual ~TNeuralNetDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport train(TNeuralNet& /*tool*/, const TDataset& /*data*/) { return TReport::unavailable(); }
    virtual std::optional<TPrediction> predict(TNeuralNet& /*tool*/, const std::vector<double>& /*x*/) { return std::nullopt; }
};

/** 6. L'apprentissage profond : un réseau profond, sur de vraies données. */
class TDeepNetDeepBase {
public:
    virtual ~TDeepNetDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TReport train(TDeepNet& /*tool*/, const TDataset& /*data*/) { return TReport::unavailable(); }
    virtual TReport evaluate(TDeepNet& /*tool*/, const TDataset& /*data*/) { return TReport::unavailable(); }
    virtual std::optional<TPrediction> predict(TDeepNet& /*tool*/, const std::vector<double>& /*x*/) { return std::nullopt; }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence::core {
    using ::ai::tambo::tmodeler::TClassifierDeepBase;
    using ::ai::tambo::tmodeler::TDeepNetDeepBase;
    using ::ai::tambo::tmodeler::TLearnerDeepBase;
    using ::ai::tambo::tmodeler::TNeuralNetDeepBase;
    using ::ai::tambo::tmodeler::TNeuronDeepBase;
    using ::ai::tambo::tmodeler::TRecommenderDeepBase;
}
