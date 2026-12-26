/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Tany.h"

#include <charconv>
#include <cmath>
#include <locale>
#include <sstream>

#include "core/Json.h"

namespace ai::tambo::tmodeler {

std::string numberText(double v) {
    return std::isfinite(v) ? Json(v).dump() : std::isnan(v) ? "NaN" : v > 0 ? "9e999" : "-9e999";
}

std::string cellText(const Tany& v) {
    if (auto i = std::get_if<std::int64_t>(&v)) return std::to_string(*i);
    if (auto d = std::get_if<double>(&v)) return numberText(*d);
    if (auto s = std::get_if<std::string>(&v)) return *s;
    return "";
}

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

/** `[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?` ; [whole] : ni point ni exposant. */
bool isNumber(const char* p, const char* end, bool& whole) {
    whole = true;
    if (p < end && (*p == '+' || *p == '-')) p++;
    const char* start = p;
    while (p < end && digit(*p)) p++;
    bool digits = p > start;
    if (p < end && *p == '.') {
        whole = false;
        const char* after = ++p;
        while (p < end && digit(*p)) p++;
        digits = digits || p > after;
    }
    if (!digits) return false;
    if (p < end && (*p == 'e' || *p == 'E')) {
        whole = false;
        if (++p < end && (*p == '+' || *p == '-')) p++;
        const char* after = p;
        while (p < end && digit(*p)) p++;
        if (p == after) return false;
    }
    return p == end;
}

double toDouble(const char* begin, const char* end) {
    if (*begin == '+') begin++;
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    double v = 0;
    const auto r = std::from_chars(begin, end, v);
    if (r.ec == std::errc()) return v;
#endif
    std::istringstream in(std::string(begin, end));
    in.imbue(std::locale::classic());
    double w = 0;
    in >> w;
    return w;
}

/** La place du caractère suivant : un caractère peut prendre plusieurs octets (UTF-8). */
std::size_t next(const std::string& s, std::size_t i) {
    i++;
    while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) i++;
    return i;
}

char plain(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

} // namespace

Tany asNumber(const Tany& v) {
    auto s = std::get_if<std::string>(&v);
    if (!s) return v;
    const char* b = s->data();
    const char* e = b + s->size();
    while (b < e && std::isspace(static_cast<unsigned char>(*b))) b++;
    while (e > b && std::isspace(static_cast<unsigned char>(e[-1]))) e--;
    bool whole = false;
    if (!isNumber(b, e, whole)) return v;
    if (whole) {
        std::int64_t i = 0;
        const char* from = *b == '+' ? b + 1 : b;
        const auto r = std::from_chars(from, e, i);
        if (r.ec == std::errc() && r.ptr == e) return Tany(i);
    }
    return Tany(toDouble(b, e));
}

int compareCells(const Tany& a, const Tany& b) {
    auto rank = [](const Tany& v) { return v.index() == 0 ? 0 : v.index() == 3 ? 2 : 1; };
    if (rank(a) != rank(b)) return rank(a) < rank(b) ? -1 : 1;
    if (a.index() == 0) return 0;
    if (a.index() == 3) {
        const int c = std::get<std::string>(a).compare(std::get<std::string>(b));      // octet par octet : l'ordre de la base
        return c < 0 ? -1 : c > 0 ? 1 : 0;
    }
    if (a.index() == 1 && b.index() == 1) {
        const auto x = std::get<std::int64_t>(a), y = std::get<std::int64_t>(b);
        return x < y ? -1 : x > y ? 1 : 0;
    }
    auto real = [](const Tany& v) { auto i = std::get_if<std::int64_t>(&v); return i ? static_cast<double>(*i) : std::get<double>(v); };
    const double x = real(a), y = real(b);
    return x < y ? -1 : x > y ? 1 : 0;
}

bool likeText(const std::string& text, const std::string& pattern) {
    std::size_t t = 0, p = 0, star = std::string::npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && pattern[p] == '%') { star = p++; mark = t; }
        else if (p < pattern.size() && pattern[p] == '_') { t = next(text, t); p++; }
        else if (p < pattern.size() && plain(pattern[p]) == plain(text[t])) { t++; p++; }
        else if (star != std::string::npos) { mark = next(text, mark); t = mark; p = star + 1; }
        else return false;
    }
    while (p < pattern.size() && pattern[p] == '%') p++;
    return p == pattern.size();
}

std::string spokenCell(const Tany& v) {
    if (absent(v)) return "rien";
    if (auto s = std::get_if<std::string>(&v)) return "\"" + *s + "\"";
    return cellText(v);
}

std::string sqlLiteral(const Tany& v) {
    if (absent(v)) return "NULL";
    auto s = std::get_if<std::string>(&v);
    if (!s) return cellText(v);
    std::string r = "'";
    for (char c : *s) { r += c; if (c == '\'') r += c; }
    return r + "'";
}

} // namespace ai::tambo::tmodeler
