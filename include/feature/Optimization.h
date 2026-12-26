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

#include <optional>
#include "ResponseMode.h"

namespace ai::tambo::tmodeler {

/**
 * Le niveau d'optimisation d'une fonctionnalité ([TFeature]) : TModeler applique lui-même les réglages connus de ce niveau.
 *
 *     class CreateMessageFeature : public TFeature<Message> {
 *         Optimization optimization() const override { return Optimization::HIGH; }
 *     };
 *
 * | Niveau | saveRaw | flashMode | responseMode | resolveDepth | disableDeepLink (flux rendu) |
 * |---|---|---|---|---|---|
 * | NONE   | celui de la fonctionnalité | celui de la fonctionnalité | FILE | 3 | non |
 * | LOW    | oui | oui | FILE | 3 | non |
 * | MEDIUM | oui | oui | TEXT | 1 | non |
 * | HIGH   | oui | oui | TEXT | 0 | oui |
 *
 * Avec MEDIUM ou HIGH, la réponse revient en ligne : pas de second aller-retour.
 * Avec HIGH, les objets reçus n'ont que leurs données brutes : rattacher à la main les liens connus (`message.creator = editor`),
 * et vérifier un lien avec `x.available()` avant de le lire.
 */
enum class Optimization { NONE, LOW, MEDIUM, HIGH };

/** Ce qu'un niveau fixe ; rien : c'est le réglage de la fonctionnalité qui vaut. */
struct OptimizationLevel {
    std::optional<bool> saveRaw, flashMode;
    std::optional<ResponseMode> responseMode;
    std::optional<int> resolveDepth;
    bool disableDeepLink = false;
};

const OptimizationLevel& levelOf(Optimization v);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::levelOf;
    using ::ai::tambo::tmodeler::Optimization;
    using ::ai::tambo::tmodeler::OptimizationLevel;
}
