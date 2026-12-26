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

#include "FileField.h"
#include "utils/DocType.h"

namespace ai::tambo::tmodeler {

/** Un document : pdf, doc, docx, xls, xlsx, ppt, pptx, txt, csv, rtf. */
class DocField : public TFileField<DocField> {
public:
    using TFileField::operator=;
    /** Seulement ceux-là : `DocField().include(DocType::PDF)`. */
    template <class... T>
    DocField& include(T... types) { return keep({ types... }); }
    /** Tous ceux acceptés jusqu'ici, sauf ceux-là. */
    template <class... T>
    DocField& exclude(T... types) { return drop({ types... }); }

protected:
    const TFileLimits& usual() const override;

private:
    DocField& keep(const std::vector<DocType>& types);
    DocField& drop(const std::vector<DocType>& types);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media {
    using ::ai::tambo::tmodeler::DocField;
}
