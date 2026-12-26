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
#include <string>
#include <vector>

#include "FileCategory.h"

namespace ai::tambo::tmodeler {

/** Un fichier ou un dossier de l'appareil : son chemin, ce qu'on en sait, et ce qu'on y lit ou écrit. Les chemins sont en UTF-8, avec des « / ». */
class TFile {
public:
    TFile() = default;
    explicit TFile(std::string path) : _path(std::move(path)) {}
    explicit TFile(const char* path) : _path(path ? path : "") {}
    TFile(const TFile& dir, const std::string& name);

    static TFile fromPath(const std::string& path) { return TFile(path); }
    /** Un fichier vide et neuf, dans le dossier temporaire de l'appareil. */
    static TFile tempFile(const std::string& prefix = "tmp", const std::string& suffix = "");
    static std::string separator() { return "/"; }

    // ------------------------------------------------------------ où il est

    /** Son chemin complet ; tel qu'on l'a donné s'il n'existe pas. */
    std::string path() const;
    /** Son adresse, quand il n'est pas sur l'appareil ; vide sinon. */
    std::string url() const { return exists() ? "" : _path; }
    bool exists() const;
    bool isDirectory() const;
    TFile parent() const;
    std::vector<TFile> listFiles() const;

    // ------------------------------------------------------------ ce qu'on en sait

    std::string name() const;
    /** En minuscules, sans le point : `jpg`. */
    std::string extension() const;
    std::string mimeType() const;
    /** En octets ; 0 s'il n'existe pas. */
    std::int64_t length() const;
    /** `1.5 KB`. */
    std::string humanSize() const;
    /** En millisecondes depuis 1970 ; 0 s'il n'existe pas. */
    std::int64_t lastModified() const;
    FileCategory typeCategory() const;
    /** Même chemin, même taille. */
    bool sameAs(const TFile& other) const;

    // ------------------------------------------------------------ lire et écrire
    // Une lecture ou une écriture impossible lève `std::runtime_error`.

    std::string readText() const;
    void writeText(const std::string& text, bool append = false) const;
    /** Les [limit] premières lignes. */
    std::vector<std::string> readLines(int limit) const;
    /** Les [limit] premiers caractères. */
    std::string readChars(int limit) const;
    std::vector<unsigned char> readBytes() const;
    void writeBytes(const std::vector<unsigned char>& bytes, bool append = false) const;
    std::vector<unsigned char> readBytesChunk(int size) const;
    void appendBytesChunk(const std::vector<unsigned char>& bytes) const { writeBytes(bytes, true); }
    void appendTextChunk(const std::string& text) const { writeText(text, true); }

    // ------------------------------------------------------------ le déplacer, le supprimer
    // Vrai si c'est fait.

    bool mkdir() const;
    /** Avec les dossiers qui le contiennent. */
    bool mkdirs() const;
    /** Dans le même dossier, sous ce nom : ce fichier désigne ensuite le nouveau. */
    bool renameTo(const std::string& name);
    bool renameTo(const TFile& dest) const;
    /** Sans [overwrite], un fichier déjà là n'est pas remplacé. */
    bool copyTo(const TFile& dest, bool overwrite = false) const;
    bool moveTo(const TFile& dest, bool overwrite = false) const;
    /** Un fichier, ou un dossier vide. */
    bool del() const;
    bool deleteRecursively() const;
    /** Vide le dossier, et le garde. */
    bool clearDir() const;

    // ------------------------------------------------------------ ce qu'il contient ; 0 quand on ne sait pas le lire

    /** En pixels : PNG, JPEG, GIF, BMP, WebP. */
    int getImageWidth() const;
    int getImageHeight() const;
    /** En secondes : WAV. */
    std::int64_t getAudioDuration() const;
    /** En kbit/s : WAV. */
    int getAudioBitrate() const;
    std::int64_t getVideoDuration() const { return 0; }
    int getVideoBitrate() const { return 0; }
    int getPdfPageCount() const { return 0; }

    bool operator==(const TFile& o) const { return path() == o.path(); }
    bool operator!=(const TFile& o) const { return !(*this == o); }

private:
    std::string _path;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::media::utils {
    using ::ai::tambo::tmodeler::TFile;
}
