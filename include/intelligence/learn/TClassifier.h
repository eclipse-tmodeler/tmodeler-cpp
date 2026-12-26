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
#include <string>
#include <vector>
#include "TLearnData.h"

namespace ai::tambo::tmodeler {

/**
 * 2. Le classement d'un texte : ranger les messages, par exemple.
 *
 *     TClassifier cls;
 *     cls.train({ { "mon build échoue", "bug" }, { "merci !", "remerciement" } });
 *     if (const auto p = cls.predict("gradle plante")) show(p->label);
 */
class TClassifier {
public:
    explicit TClassifier(const std::function<void(TClassifier&)>& block = nullptr) { if (block) block(*this); }
    std::vector<std::string> labels;
    /** La confiance qu'il faut ; en dessous, [predict] ne rend rien. */
    double threshold = 0.0;
    /** Ce que le moteur a appris. */
    std::any state;

    bool available() const;
    TReport train(const std::vector<TExample>& examples);
    std::optional<TPrediction> predict(const std::string& text);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::intelligence::learn {
    using ::ai::tambo::tmodeler::TClassifier;
}
