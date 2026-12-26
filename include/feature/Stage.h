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
#include <utility>

namespace ai::tambo::tmodeler {

/** Où en est une fonctionnalité ([TFeature]). */
enum class Stage {
    FS_RECEIVED, FS_STARTED, TSM_SCHEDULED, TSM_STARTED, META_PREPARING, META_LOADING, REQUESTING, RESPONSE_READY, STREAMING, PARSING, COMPLETED, FAILED
};

/** Le premier et le dernier pour cent de cette étape. */
std::pair<int, int> range(Stage stage);
/** L'avancement de l'ensemble, de 0 à 100 ; [subProgress] : celui de l'étape, de 0 à 100. */
int computeProgress(Stage stage, std::optional<int> subProgress);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::computeProgress;
    using ::ai::tambo::tmodeler::range;
    using ::ai::tambo::tmodeler::Stage;
}
