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

namespace ai::tambo::tmodeler {

/** Une image : jpg, png, gif, bmp, webp, heic, tiff. */
class ImageField : public TFileField<ImageField> {
public:
    using TFileField::operator=;
    ImageField& minWidth(int px) { relimit().minWidth = px; return *this; }
    ImageField& minHeight(int px) { relimit().minHeight = px; return *this; }

protected:
    const TFileLimits& usual() const override;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media {
    using ::ai::tambo::tmodeler::ImageField;
}
