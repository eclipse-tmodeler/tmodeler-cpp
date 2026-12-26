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

#include "../base/BaseField.h"
#include "utils/TFile.h"

namespace ai::tambo::tmodeler {

/** Ce qu'un champ de fichier accepte. */
struct TFileLimits {
    std::optional<std::int64_t> minBytes, maxBytes, maxSeconds;
    std::optional<int> maxKbps, minWidth, minHeight, maxWidth, maxHeight;
    /** Vide : toutes. */
    std::vector<std::string> extensions, mimeTypes;
    std::string localDir, serverDir;
};

/** Un champ de fichier, sans son type : la colonne garde son chemin, relatif au dossier [localMediaDir] s'il est donné. */
class FileFieldGb : public BaseField {
public:
    bool isMedia() const override { return true; }
    void setValue(Tany v) override;

    const std::string& localMediaDir() const { return limits().localDir; }
    const std::string& serverMediaDir() const { return limits().serverDir; }
    /** Le fichier : là où il est sur l'appareil, ou son adresse. */
    TFile file() const { return resolve(cellText(clearValue())); }
    /** Il existe, et il respecte tout ce que le champ demande. */
    bool isValid(const TFile& f) const { return refusal(f).empty(); }
    bool isValid(const std::string& path) const { return path.find_first_not_of(" \t\r\n") != std::string::npos; }
    /** Pourquoi ce fichier est refusé ; vide s'il est accepté. */
    std::string refusal(const TFile& f) const;

protected:
    explicit FileFieldGb(TFtype type) : BaseField(type) {}
    FileFieldGb(const FileFieldGb&) = default;
    FileFieldGb(FileFieldGb&&) noexcept = default;
    FileFieldGb& operator=(const FileFieldGb&) = default;
    FileFieldGb& operator=(FileFieldGb&&) noexcept = default;

    /** Ce qu'accepte ce genre de champ quand on n'a rien réglé. */
    virtual const TFileLimits& usual() const;
    const TFileLimits& limits() const;
    TFileLimits& relimit();
    TFile resolve(const std::string& stored) const;
    /** Le chemin gardé dans la colonne. */
    std::string stored(const TFile& f) const;
    void require(const TFile& f) const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media {
    using ::ai::tambo::tmodeler::FileFieldGb;
    using ::ai::tambo::tmodeler::TFileLimits;
}
