/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/media/FileField.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "field/media/AudioField.h"
#include "field/media/DocField.h"
#include "field/media/ImageField.h"
#include "field/media/VideoField.h"

namespace ai::tambo::tmodeler {

namespace {

bool same(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

bool any(const std::vector<std::string>& all, const std::string& one) {
    return all.empty() || std::any_of(all.begin(), all.end(), [&](const std::string& s) { return same(s, one); });
}

TFileLimits only(std::vector<std::string> extensions, std::vector<std::string> mimeTypes) {
    TFileLimits l;
    l.extensions = std::move(extensions);
    l.mimeTypes = std::move(mimeTypes);
    return l;
}

} // namespace

const TFileLimits& FileFieldGb::usual() const {
    static const TFileLimits all;
    return all;
}

const TFileLimits& FileFieldGb::limits() const {
    const auto* mine = static_cast<const TFileLimits*>(settings().more.get());
    return mine ? *mine : usual();
}

TFileLimits& FileFieldGb::relimit() {
    auto mine = std::make_shared<TFileLimits>(limits());
    TFileLimits& r = *mine;
    edit().more = std::move(mine);
    return r;
}

void FileFieldGb::setValue(Tany v) {
    const auto* s = std::get_if<std::string>(&v);
    if (!s || !isValid(*s)) _value = Tany();
    else _value = std::move(v);
}

TFile FileFieldGb::resolve(const std::string& stored) const {
    const std::string& dir = localMediaDir();
    return TFile(dir.empty() || stored.empty() ? stored : dir + "/" + stored);
}

std::string FileFieldGb::stored(const TFile& f) const {
    const std::string path = f.path();
    if (localMediaDir().empty()) return path;
    const std::string dir = TFile(localMediaDir()).path();
    if (path.compare(0, dir.size(), dir) != 0) return path;
    const std::size_t from = path.find_first_not_of('/', dir.size());
    return from == std::string::npos ? "" : path.substr(from);
}

std::string FileFieldGb::refusal(const TFile& f) const {
    const TFileLimits& l = limits();
    if (!f.exists()) return "il n'existe pas";
    if (f.isDirectory()) return "c'est un dossier";
    const std::int64_t size = f.length();
    if (l.minBytes && size < *l.minBytes) return "trop petit (" + f.humanSize() + ")";
    if (l.maxBytes && size > *l.maxBytes) return "trop gros (" + f.humanSize() + ")";
    if (!any(l.extensions, f.extension())) return "extension « " + f.extension() + " » pas acceptée";
    if (!any(l.mimeTypes, f.mimeType())) return "type " + f.mimeType() + " pas accepté";
    if (l.minWidth || l.maxWidth || l.minHeight || l.maxHeight) {
        const int w = f.getImageWidth(), h = f.getImageHeight();
        const std::string size2 = std::to_string(w) + " x " + std::to_string(h);
        if ((l.minWidth && w < *l.minWidth) || (l.minHeight && h < *l.minHeight)) return "image trop petite (" + size2 + ")";
        if ((l.maxWidth && w > *l.maxWidth) || (l.maxHeight && h > *l.maxHeight)) return "image trop grande (" + size2 + ")";
    }
    const bool video = f.typeCategory() == FileCategory::VIDEO;
    if (l.maxSeconds && (video ? f.getVideoDuration() : f.getAudioDuration()) > *l.maxSeconds) return "trop long";
    if (l.maxKbps && (video ? f.getVideoBitrate() : f.getAudioBitrate()) > *l.maxKbps) return "débit trop élevé";
    return "";
}

void FileFieldGb::require(const TFile& f) const {
    const std::string why = refusal(f);
    if (why.empty()) return;
    throw std::invalid_argument("Invalid file : " + f.path() + " (" + (name().empty() ? "" : name() + " : ") + why + ")");
}

// ---------------------------------------------------------------- image, son, vidéo, document

const TFileLimits& ImageField::usual() const {
    static const TFileLimits l = only({ "jpg", "jpeg", "png", "gif", "bmp", "webp", "heic", "tiff" },
        { "image/jpeg", "image/png", "image/gif", "image/bmp", "image/webp", "image/heic", "image/tiff" });
    return l;
}

const TFileLimits& AudioField::usual() const {
    static const TFileLimits l = only({ "mp3", "wav", "aac", "flac", "ogg", "m4a", "wma", "webm", "opus" },
        { "audio/mpeg", "audio/wav", "audio/aac", "audio/flac", "audio/ogg", "audio/mp4", "audio/webm", "audio/x-ms-wma", "video/webm", "application/octet-stream" });
    return l;
}

const TFileLimits& VideoField::usual() const {
    static const TFileLimits l = only({ "mp4", "mov", "avi", "mkv", "flv", "wmv", "webm" },
        { "video/mp4", "video/quicktime", "video/x-matroska", "video/avi", "video/x-flv", "video/x-ms-wmv", "video/webm" });
    return l;
}

namespace {

TFileLimits documents(const std::vector<DocType>& types) {
    TFileLimits l;
    for (const DocType t : types) { l.extensions.push_back(docExtension(t)); l.mimeTypes.push_back(docMime(t)); }
    return l;
}

} // namespace

const TFileLimits& DocField::usual() const {
    static const TFileLimits l = documents(docTypes());
    return l;
}

DocField& DocField::keep(const std::vector<DocType>& types) {
    const TFileLimits only = documents(types);
    TFileLimits& l = relimit();
    l.extensions = only.extensions;
    l.mimeTypes = only.mimeTypes;
    return *this;
}

DocField& DocField::drop(const std::vector<DocType>& types) {
    std::vector<DocType> left;
    for (const DocType t : docTypes())
        if (any(limits().extensions, docExtension(t)) && std::find(types.begin(), types.end(), t) == types.end()) left.push_back(t);
    return keep(left);
}

} // namespace ai::tambo::tmodeler
