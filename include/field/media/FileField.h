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

#include "../base/TField.h"
#include "FileFieldGb.h"

namespace ai::tambo::tmodeler {

/**
 * Ce que tous les champs de fichier ont en commun ; [D] est leur classe (`ImageField`).
 * `x.photo = TFile("…/a.png")` vérifie que le fichier existe et qu'il est accepté : sinon `std::invalid_argument`.
 * `x.photo = "photos/a.png"` note un chemin, relatif au dossier du champ, ou une adresse, sans rien vérifier.
 */
template <class D>
class TFileField : public TField<D, TFile, FileFieldGb> {
    using Up = TField<D, TFile, FileFieldGb>;

public:
    TFileField() : Up(TFtype::TEXT) {}
    using Up::operator=;

    Tany column(const TFile& v) const { return Tany(this->stored(v)); }
    Tany column(const std::string& path) const { return Tany(path); }
    Tany column(const char* path) const { return path ? Tany(std::string(path)) : Tany(); }
    TFile fromColumn(const Tany& cell) const { return this->resolve(cellText(cell)); }

    using Up::set;
    template <class V, Taccepts<D, V> = 0>
    void set(const V& v) {
        if constexpr (std::is_same_v<V, TFile>) this->require(v);
        Up::set(v);
    }

    // ------------------------------------------------------------ ce qu'il accepte

    /** En octets ; rien : pas de limite. */
    D& size(std::optional<std::int64_t> min, std::optional<std::int64_t> max = std::nullopt) { this->relimit().minBytes = min; this->relimit().maxBytes = max; return this->self(); }
    template <class... S>
    D& extension(const S&... all) { this->relimit().extensions = { std::string(all)... }; return this->self(); }
    template <class... S>
    D& mimeType(const S&... all) { this->relimit().mimeTypes = { std::string(all)... }; return this->self(); }
    D& maxDuration(std::int64_t seconds) { this->relimit().maxSeconds = seconds; return this->self(); }
    D& maxWidth(int px) { this->relimit().maxWidth = px; return this->self(); }
    D& maxHeight(int px) { this->relimit().maxHeight = px; return this->self(); }
    /** Le dossier de l'appareil, ou l'adresse du serveur, où sont ses fichiers. */
    D& localDir(const std::string& p) { this->relimit().localDir = p; return this->self(); }
    D& serverDir(const std::string& p) { this->relimit().serverDir = p; return this->self(); }
};

/** Un fichier de n'importe quel genre : `FileField piece;`. */
class FileField : public TFileField<FileField> {
public:
    using TFileField::operator=;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media {
    using ::ai::tambo::tmodeler::FileField;
    using ::ai::tambo::tmodeler::TFileField;
}
