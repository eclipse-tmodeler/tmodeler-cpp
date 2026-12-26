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

#include <functional>
#include <optional>
#include <string>
#include "Stage.h"

namespace ai::tambo::tmodeler {

/** Ce qu'une fonctionnalité annonce pendant qu'elle avance. */
struct FeatureEvent {
    Stage stage = Stage::FS_RECEIVED;
    /** L'ensemble, de 0 à 100. */
    int progress = 0;
    /** L'étape seule, de 0 à 100. */
    std::optional<int> subProgress;
    std::optional<std::string> message;
    /** Ce qui n'a pas marché. */
    std::optional<std::string> error;
};

/** Reçoit les annonces d'une fonctionnalité, sur le fil de l'écran : `feature->observer([](const FeatureEvent& e) { … })`. */
using FeatureObserver = std::function<void(const FeatureEvent& event)>;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::FeatureEvent;
    using ::ai::tambo::tmodeler::FeatureObserver;
}
