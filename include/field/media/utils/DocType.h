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

#include <string>
#include <vector>

namespace ai::tambo::tmodeler {

/** Les documents qu'un `DocField` peut accepter. */
enum class DocType { PDF, DOC, DOCX, XLS, XLSX, PPT, PPTX, TXT, CSV, RTF };

/** `PDF` → `pdf`. */
std::string docExtension(DocType type);
std::string docMime(DocType type);
const std::vector<DocType>& docTypes();

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media::utils {
    using ::ai::tambo::tmodeler::DocType;
}
