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
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

/** Des exemples chiffrés : chaque entrée [x] et sa sortie attendue [y]. Lève `std::invalid_argument` s'il n'y en a pas autant. */
class TDataset {
public:
    TDataset(std::vector<std::vector<double>> x, std::vector<double> y);
    std::size_t size() const { return x.size(); }
    /** Coupe en deux, par exemple 0.8 : apprentissage, puis vérification. */
    std::pair<TDataset, TDataset> split(double ratio) const;
    std::vector<std::vector<double>> x;
    std::vector<double> y;
};

/** Un texte et sa classe. */
struct TExample { std::string text, label; };

/** Une personne a vu, aimé ou acheté un objet ; [weight] : combien cela compte. */
struct TInteraction { std::int64_t userId = 0, itemId = 0; double weight = 1.0; };

struct TScore { std::int64_t itemId = 0; double score = 0.0; };

/** La classe trouvée, et la confiance, de 0 à 1. */
struct TPrediction { std::string label; double confidence = 0.0; };

/** Le compte rendu d'un apprentissage. */
struct TReport {
    bool ok = false;
    std::optional<double> loss, accuracy;
    int epochs = 0;
    std::optional<std::string> message;
    static TReport unavailable(std::string message = "pas disponible dans cette version") { return { false, std::nullopt, std::nullopt, 0, std::move(message) }; }
};

enum class TActivation { SIGMOID, TANH, RELU, SOFTMAX, LINEAR };

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TActivation;
    using ::ai::tambo::tmodeler::TDataset;
    using ::ai::tambo::tmodeler::TExample;
    using ::ai::tambo::tmodeler::TInteraction;
    using ::ai::tambo::tmodeler::TPrediction;
    using ::ai::tambo::tmodeler::TReport;
    using ::ai::tambo::tmodeler::TScore;
}
