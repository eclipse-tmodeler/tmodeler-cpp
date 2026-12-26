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

namespace ai::tambo::tmodeler {

/** Le genre d'un fichier, d'après son extension. */
enum class FileCategory { IMAGE, VIDEO, AUDIO, DOCUMENT, OTHER };

enum class MediaType { IMAGE, VIDEO, AUDIO, DOCUMENT, OTHER };

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media::utils {
    using ::ai::tambo::tmodeler::FileCategory;
    using ::ai::tambo::tmodeler::MediaType;
}
