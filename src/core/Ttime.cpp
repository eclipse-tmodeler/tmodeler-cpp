/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Ttime.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace ai::tambo::tmodeler {

namespace {

std::tm localTime(std::time_t t) {
    std::tm r{};
#ifdef _WIN32
    localtime_s(&r, &t);
#else
    localtime_r(&t, &r);
#endif
    return r;
}

/** Le nombre de jours depuis le 1er janvier 1970, et l'inverse : calendrier grégorien, sans passer par le fuseau. */
std::int64_t daysOf(int y, int m, int d) {
    y -= m <= 2;
    const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<std::int64_t>(doe) - 719468;
}

void dateOf(std::int64_t z, LocalDateTime& t) {
    z += 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    t.day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    t.month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    t.year = static_cast<int>(static_cast<std::int64_t>(yoe) + era * 400 + (t.month <= 2));
}

constexpr std::int64_t DAY = 86400;

/** Des secondes comptées depuis 1970, sans fuseau. */
std::int64_t secondsOf(const LocalDateTime& t) {
    return daysOf(t.year, t.month, t.day) * DAY + t.hour * 3600 + t.minute * 60 + t.second;
}

LocalDateTime ofSeconds(std::int64_t s, int nano) {
    LocalDateTime t;
    std::int64_t days = s / DAY, rest = s % DAY;
    if (rest < 0) { rest += DAY; days--; }
    dateOf(days, t);
    t.hour = static_cast<int>(rest / 3600);
    t.minute = static_cast<int>(rest % 3600 / 60);
    t.second = static_cast<int>(rest % 60);
    t.nanosecond = nano;
    return t;
}

bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
int daysIn(int y, int m) {
    static const int n[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return m == 2 && leap(y) ? 29 : n[m - 1];
}

bool valid(const LocalDateTime& t) {
    return t.month >= 1 && t.month <= 12 && t.day >= 1 && t.day <= daysIn(t.year, t.month) && t.hour <= 23 && t.minute <= 59 && t.second <= 59;
}

} // namespace

bool LocalDateTime::parse(const std::string& s, LocalDateTime& out) {
    std::size_t i = 0;
    auto digits = [&](int n, int& v) {
        if (i + n > s.size()) return false;
        v = 0;
        for (int k = 0; k < n; k++, i++) {
            if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
            v = v * 10 + (s[i] - '0');
        }
        return true;
    };
    auto sign = [&](char c) { if (i >= s.size() || s[i] != c) return false; i++; return true; };
    LocalDateTime t;
    if (!digits(4, t.year) || !sign('-') || !digits(2, t.month) || !sign('-') || !digits(2, t.day)) return false;
    if (i < s.size()) {
        if (s[i] != 'T' && s[i] != ' ') return false;
        i++;
        if (!digits(2, t.hour) || !sign(':') || !digits(2, t.minute)) return false;
        if (i < s.size() && s[i] == ':') {
            i++;
            if (!digits(2, t.second)) return false;
            if (i < s.size() && s[i] == '.') {
                i++;
                int n = 0, scale = 100000000;
                while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) { if (n++ < 9) { t.nanosecond += (s[i] - '0') * scale; scale /= 10; } i++; }
                if (n == 0) return false;
            }
        }
        if (i < s.size() && s[i] == 'Z') i++;
        else if (i < s.size() && (s[i] == '+' || s[i] == '-')) {         // un décalage : ramené à l'heure universelle, comme Kotlin
            const int way = s[i++] == '+' ? -1 : 1;
            int h = 0, m = 0;
            if (!digits(2, h)) return false;
            if (i < s.size() && s[i] == ':') i++;
            if (i < s.size() && !digits(2, m)) return false;
            if (i != s.size() || !valid(t)) return false;
            out = ofSeconds(secondsOf(t) + way * (h * 3600 + m * 60), t.nanosecond);
            return true;
        }
    }
    if (i != s.size() || !valid(t)) return false;
    out = t;
    return true;
}

LocalDateTime LocalDateTime::of(std::chrono::system_clock::time_point p) {
    const std::int64_t nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(p.time_since_epoch()).count();
    std::int64_t s = nanos / 1000000000, rest = nanos % 1000000000;
    if (rest < 0) { rest += 1000000000; s--; }
    const std::tm tm = localTime(static_cast<std::time_t>(s));
    return { tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, static_cast<int>(rest) };
}

LocalDateTime LocalDateTime::now() { return of(std::chrono::system_clock::now()); }

LocalDateTime LocalDateTime::utc() {
    const std::int64_t nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return ofSeconds(nanos / 1000000000, static_cast<int>(nanos % 1000000000));
}

std::string LocalDateTime::date() const {
    char b[32];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", year, month, day);
    return b;
}

std::string LocalDateTime::toString() const {
    char b[48];
    int n = std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d", year, month, day, hour, minute);
    if (second != 0 || nanosecond != 0) n += std::snprintf(b + n, sizeof b - n, ":%02d", second);
    if (nanosecond != 0) {
        if (nanosecond % 1000000 == 0) std::snprintf(b + n, sizeof b - n, ".%03d", nanosecond / 1000000);
        else if (nanosecond % 1000 == 0) std::snprintf(b + n, sizeof b - n, ".%06d", nanosecond / 1000);
        else std::snprintf(b + n, sizeof b - n, ".%09d", nanosecond);
    }
    return b;
}

std::chrono::system_clock::time_point LocalDateTime::instant() const {
    std::tm tm{};
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_sec = second;
    tm.tm_isdst = -1;                   // heure d'été : à la bibliothèque du système de le savoir
    return std::chrono::system_clock::from_time_t(std::mktime(&tm)) + std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::nanoseconds(nanosecond));
}

LocalDateTime LocalDateTime::plus(std::chrono::nanoseconds d) const {
    return of(instant() + std::chrono::duration_cast<std::chrono::system_clock::duration>(d));
}

LocalDateTime LocalDateTime::plusDays(int days) const { return ofSeconds(secondsOf(*this) + days * DAY, nanosecond); }

int LocalDateTime::compare(const LocalDateTime& o) const {
    const std::int64_t a = secondsOf(*this), b = secondsOf(o);
    if (a != b) return a < b ? -1 : 1;
    return nanosecond < o.nanosecond ? -1 : nanosecond > o.nanosecond ? 1 : 0;
}

std::chrono::system_clock::time_point str2time(const std::string& text) {
    LocalDateTime t;
    if (LocalDateTime::parse(text, t)) return t.instant();
    for (const char* format : { "%d/%m/%Y %H:%M:%S", "%d-%m-%Y", "%m/%d/%Y %I:%M %p", "%H:%M:%S", "%H:%M", "%I:%M %p" }) {
        std::tm tm{};
        std::istringstream in(text);
        in >> std::get_time(&tm, format);
        if (in.fail()) continue;
        tm.tm_isdst = -1;
        return std::chrono::system_clock::from_time_t(std::mktime(&tm));
    }
    throw std::invalid_argument("Format de date non reconnu: " + text);
}

std::string time2str(const std::chrono::system_clock::time_point& t, const std::string& format) {
    const std::tm tm = localTime(std::chrono::system_clock::to_time_t(t));
    std::ostringstream out;
    out << std::put_time(&tm, format.c_str());
    return out.str();
}

} // namespace ai::tambo::tmodeler
