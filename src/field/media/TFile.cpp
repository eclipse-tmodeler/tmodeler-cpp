/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/media/utils/TFile.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/types.h>

#include "field/media/utils/DocType.h"

namespace ai::tambo::tmodeler {

namespace fs = std::filesystem;

namespace {

fs::path at(const std::string& utf8) {
#ifdef __cpp_char8_t
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return fs::u8path(utf8);
#endif
}

std::string text(const fs::path& p) {
    const auto s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

struct Kind { const char* extension; const char* mime; FileCategory category; };

const Kind KINDS[] = {
    { "jpg", "image/jpeg", FileCategory::IMAGE }, { "jpeg", "image/jpeg", FileCategory::IMAGE }, { "png", "image/png", FileCategory::IMAGE },
    { "gif", "image/gif", FileCategory::IMAGE }, { "bmp", "image/bmp", FileCategory::IMAGE }, { "webp", "image/webp", FileCategory::IMAGE },
    { "heic", "image/heic", FileCategory::IMAGE }, { "tiff", "image/tiff", FileCategory::IMAGE },
    { "mp4", "video/mp4", FileCategory::VIDEO }, { "mov", "video/quicktime", FileCategory::VIDEO }, { "avi", "video/avi", FileCategory::VIDEO },
    { "mkv", "video/x-matroska", FileCategory::VIDEO }, { "flv", "video/x-flv", FileCategory::VIDEO }, { "wmv", "video/x-ms-wmv", FileCategory::VIDEO },
    { "webm", "video/webm", FileCategory::VIDEO },
    { "mp3", "audio/mpeg", FileCategory::AUDIO }, { "wav", "audio/wav", FileCategory::AUDIO }, { "aac", "audio/aac", FileCategory::AUDIO },
    { "flac", "audio/flac", FileCategory::AUDIO }, { "ogg", "audio/ogg", FileCategory::AUDIO }, { "opus", "audio/ogg", FileCategory::AUDIO },
    { "m4a", "audio/mp4", FileCategory::AUDIO }, { "wma", "audio/x-ms-wma", FileCategory::AUDIO },
};

const Kind* kindOf(const std::string& extension) {
    for (const Kind& k : KINDS) if (extension == k.extension) return &k;
    return nullptr;
}

/** Le fichier [f] ouvert ; lève si c'est impossible. */
template <class Stream>
Stream opened(const std::string& path, std::ios::openmode mode, const char* what) {
    Stream s(at(path), mode | std::ios::binary);
    if (!s) throw std::runtime_error("fichier " + path + " : " + what);
    return s;
}

using Bytes = std::vector<unsigned char>;

unsigned be(const Bytes& b, std::size_t i, int n) { unsigned v = 0; for (int k = 0; k < n; k++) v = v << 8 | b[i + static_cast<std::size_t>(k)]; return v; }
unsigned le(const Bytes& b, std::size_t i, int n) { unsigned v = 0; for (int k = n - 1; k >= 0; k--) v = v << 8 | b[i + static_cast<std::size_t>(k)]; return v; }
bool has(const Bytes& b, std::size_t i, const char* word) { const std::size_t n = std::strlen(word); return b.size() >= i + n && std::memcmp(b.data() + i, word, n) == 0; }

/** La taille écrite au début d'une image, sans la décoder. */
std::pair<int, int> imageSize(const TFile& f) {
    if (!f.exists() || f.isDirectory()) return {};
    const auto pair = [](unsigned w, unsigned h) { return std::make_pair(static_cast<int>(w), static_cast<int>(h)); };
    Bytes b;
    try { b = f.readBytesChunk(32); } catch (const std::exception&) { return {}; }
    if (b.size() >= 24 && has(b, 1, "PNG")) return pair(be(b, 16, 4), be(b, 20, 4));
    if (b.size() >= 10 && has(b, 0, "GIF8")) return pair(le(b, 6, 2), le(b, 8, 2));
    if (b.size() >= 26 && has(b, 0, "BM")) { const int h = static_cast<int>(le(b, 22, 4)); return { static_cast<int>(le(b, 18, 4)), h < 0 ? -h : h }; }
    if (b.size() >= 30 && has(b, 0, "RIFF") && has(b, 8, "WEBP")) {
        if (has(b, 12, "VP8 ")) return pair(le(b, 26, 2) & 0x3FFF, le(b, 28, 2) & 0x3FFF);
        if (has(b, 12, "VP8L")) { const unsigned v = le(b, 21, 4); return pair((v & 0x3FFF) + 1, (v >> 14 & 0x3FFF) + 1); }
        if (has(b, 12, "VP8X")) return pair(le(b, 24, 3) + 1, le(b, 27, 3) + 1);
    }
    if (b.size() < 4 || b[0] != 0xFF || b[1] != 0xD8) return {};
    std::ifstream in(at(f.path()), std::ios::binary);                       // JPEG : la taille est dans l'un des segments
    in.seekg(2);
    Bytes s(9);
    while (in.read(reinterpret_cast<char*>(s.data()), 4) && s[0] == 0xFF) {
        const unsigned mark = s[1], size = be(s, 2, 2);
        if (mark >= 0xC0 && mark <= 0xCF && mark != 0xC4 && mark != 0xC8 && mark != 0xCC)
            return in.read(reinterpret_cast<char*>(s.data()), 5) ? pair(be(s, 3, 2), be(s, 1, 2)) : std::pair<int, int>();
        if (size < 2) break;
        in.seekg(static_cast<std::streamoff>(size) - 2, std::ios::cur);
    }
    return {};
}

/** Un son WAV : ses octets par seconde, et sa durée en secondes. */
std::pair<unsigned, std::int64_t> wave(const TFile& f) {
    if (!f.exists() || f.isDirectory()) return {};
    std::ifstream in(at(f.path()), std::ios::binary);
    Bytes b(16);
    if (!in.read(reinterpret_cast<char*>(b.data()), 12) || !has(b, 0, "RIFF") || !has(b, 8, "WAVE")) return {};
    unsigned perSecond = 0;
    while (in.read(reinterpret_cast<char*>(b.data()), 8)) {
        const unsigned size = le(b, 4, 4);
        if (has(b, 0, "data")) return { perSecond, perSecond ? size / perSecond : 0 };
        std::streamoff left = static_cast<std::streamoff>(size) + (size & 1);
        if (has(b, 0, "fmt ") && size >= 16) {
            if (!in.read(reinterpret_cast<char*>(b.data()), 16)) break;
            perSecond = le(b, 8, 4);
            left -= 16;
        }
        in.seekg(left, std::ios::cur);
    }
    return {};
}

} // namespace

// ---------------------------------------------------------------- les documents

namespace {

const std::pair<const char*, const char*> DOCS[] = {
    { "pdf", "application/pdf" }, { "doc", "application/msword" }, { "docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document" },
    { "xls", "application/vnd.ms-excel" }, { "xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" },
    { "ppt", "application/vnd.ms-powerpoint" }, { "pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation" },
    { "txt", "text/plain" }, { "csv", "text/csv" }, { "rtf", "application/rtf" },
};

} // namespace

std::string docExtension(DocType type) { return DOCS[static_cast<std::size_t>(type)].first; }
std::string docMime(DocType type) { return DOCS[static_cast<std::size_t>(type)].second; }
const std::vector<DocType>& docTypes() {
    static const std::vector<DocType> all = { DocType::PDF, DocType::DOC, DocType::DOCX, DocType::XLS, DocType::XLSX, DocType::PPT, DocType::PPTX, DocType::TXT, DocType::CSV, DocType::RTF };
    return all;
}

// ---------------------------------------------------------------- où il est

TFile::TFile(const TFile& dir, const std::string& name) : _path(dir._path.empty() ? name : text(at(dir._path) / at(name))) {}

TFile TFile::tempFile(const std::string& prefix, const std::string& suffix) {
    static std::atomic<unsigned> n{ 0 };
    std::error_code e;
    const fs::path dir = fs::temp_directory_path(e);
    for (;;) {
        const TFile f(text(dir / at(prefix + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + "-" + std::to_string(++n) + suffix)));
        if (f.exists()) continue;
        f.writeText("");
        return f;
    }
}

std::string TFile::path() const {
    if (!exists()) return _path;
    std::error_code e;
    const fs::path p = fs::absolute(at(_path), e);
    return e ? _path : text(p);
}

bool TFile::exists() const { std::error_code e; return !_path.empty() && fs::exists(at(_path), e); }
bool TFile::isDirectory() const { std::error_code e; return !_path.empty() && fs::is_directory(at(_path), e); }
TFile TFile::parent() const { return TFile(text(at(path()).parent_path())); }

std::vector<TFile> TFile::listFiles() const {
    std::vector<TFile> all;
    std::error_code e;
    for (fs::directory_iterator i(at(_path), e), end; !e && i != end; i.increment(e)) all.emplace_back(text(i->path()));
    return all;
}

// ---------------------------------------------------------------- ce qu'on en sait

std::string TFile::name() const { return text(at(_path).filename()); }

std::string TFile::extension() const {
    const std::string end = text(at(_path).extension());
    return end.empty() ? "" : lower(end.substr(1));
}

std::string TFile::mimeType() const {
    const std::string end = extension();
    if (const Kind* k = kindOf(end)) return k->mime;
    for (const auto& [name, mime] : DOCS) if (end == name) return mime;
    return "application/octet-stream";
}

FileCategory TFile::typeCategory() const {
    const std::string end = extension();
    if (const Kind* k = kindOf(end)) return k->category;
    for (const auto& doc : DOCS) if (end == doc.first) return FileCategory::DOCUMENT;
    return FileCategory::OTHER;
}

std::int64_t TFile::length() const {
    std::error_code e;
    const auto n = isDirectory() ? 0 : fs::file_size(at(_path), e);
    return e ? 0 : static_cast<std::int64_t>(n);
}

std::string TFile::humanSize() const {
    static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    double v = static_cast<double>(length());
    std::size_t i = 0;
    for (; v >= 1024 && i < 4; i++) v /= 1024;
    char r[32];
    std::snprintf(r, sizeof r, "%.1f %s", v, units[i]);
    return r;
}

std::int64_t TFile::lastModified() const {
#ifdef _WIN32
    struct _stat64 s;
    return _path.empty() || _wstat64(at(_path).c_str(), &s) != 0 ? 0 : static_cast<std::int64_t>(s.st_mtime) * 1000;
#else
    struct stat s;
    return _path.empty() || ::stat(at(_path).c_str(), &s) != 0 ? 0 : static_cast<std::int64_t>(s.st_mtime) * 1000;
#endif
}

bool TFile::sameAs(const TFile& other) const { return exists() && other.exists() && length() == other.length() && path() == other.path(); }

// ---------------------------------------------------------------- lire et écrire

std::string TFile::readText() const {
    auto in = opened<std::ifstream>(_path, std::ios::in, "impossible à lire");
    return std::string(std::istreambuf_iterator<char>(in), {});
}

void TFile::writeText(const std::string& s, bool append) const {
    auto out = opened<std::ofstream>(_path, append ? std::ios::app : std::ios::trunc, "impossible à écrire");
    out.write(s.data(), static_cast<std::streamsize>(s.size()));
    if (!out.flush()) throw std::runtime_error("fichier " + _path + " : impossible à écrire");
}

std::vector<std::string> TFile::readLines(int limit) const {
    auto in = opened<std::ifstream>(_path, std::ios::in, "impossible à lire");
    std::vector<std::string> all;
    std::string line;
    while (static_cast<int>(all.size()) < limit && std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        all.push_back(line);
    }
    return all;
}

std::string TFile::readChars(int limit) const {
    auto in = opened<std::ifstream>(_path, std::ios::in, "impossible à lire");
    std::string r;
    char c = 0;
    for (int n = 0; in.get(c); r += c) if ((static_cast<unsigned char>(c) & 0xC0) != 0x80 && ++n > limit) break;       // un caractère peut prendre plusieurs octets
    return r;
}

std::vector<unsigned char> TFile::readBytes() const {
    const std::string s = readText();
    return { s.begin(), s.end() };
}

void TFile::writeBytes(const std::vector<unsigned char>& bytes, bool append) const { writeText(std::string(bytes.begin(), bytes.end()), append); }

std::vector<unsigned char> TFile::readBytesChunk(int size) const {
    auto in = opened<std::ifstream>(_path, std::ios::in, "impossible à lire");
    std::vector<unsigned char> b(static_cast<std::size_t>(std::max(size, 0)));
    in.read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(b.size()));
    b.resize(static_cast<std::size_t>(in.gcount()));
    return b;
}

// ---------------------------------------------------------------- le déplacer, le supprimer

bool TFile::mkdir() const { std::error_code e; return fs::create_directory(at(_path), e) && !e; }
bool TFile::mkdirs() const { std::error_code e; return fs::create_directories(at(_path), e) && !e; }

bool TFile::renameTo(const std::string& name) {
    const TFile to(parent(), name);
    if (!renameTo(to)) return false;
    _path = to._path;
    return true;
}

bool TFile::renameTo(const TFile& dest) const { return moveTo(dest); }

bool TFile::copyTo(const TFile& dest, bool overwrite) const {
    if (sameAs(dest)) return exists();
    std::error_code e;
    if (overwrite && exists()) fs::remove(at(dest._path), e);          // sous MinGW, `overwrite_existing` refuse toujours
    return fs::copy_file(at(_path), at(dest._path), e) && !e;
}

bool TFile::moveTo(const TFile& dest, bool overwrite) const {
    if (!exists() || (dest.exists() && !overwrite)) return false;
    std::error_code e;
    fs::rename(at(_path), at(dest._path), e);
    if (!e) return true;
    return !isDirectory() && copyTo(dest, overwrite) && del();              // d'un disque à un autre
}

bool TFile::del() const { std::error_code e; return !_path.empty() && fs::remove(at(_path), e) && !e; }
bool TFile::deleteRecursively() const { std::error_code e; return !_path.empty() && fs::remove_all(at(_path), e) > 0 && !e; }

bool TFile::clearDir() const {
    if (!isDirectory()) return false;
    const std::vector<TFile> all = listFiles();
    return std::all_of(all.begin(), all.end(), [](const TFile& f) { return f.deleteRecursively(); });
}

// ---------------------------------------------------------------- ce qu'il contient

int TFile::getImageWidth() const { return imageSize(*this).first; }
int TFile::getImageHeight() const { return imageSize(*this).second; }
std::int64_t TFile::getAudioDuration() const { return wave(*this).second; }
int TFile::getAudioBitrate() const { return static_cast<int>(wave(*this).first / 125); }

} // namespace ai::tambo::tmodeler
