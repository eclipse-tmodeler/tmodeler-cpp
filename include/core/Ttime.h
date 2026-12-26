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

#include <chrono>
#include <string>

#define DEFAULT_TIME_FORMAT "%Y-%m-%dT%H:%M:%SZ"

namespace ai::tambo::tmodeler {

/** Un jour et une heure tels qu'on les lit sur une montre, sans fuseau ; le même que `LocalDateTime` en Kotlin. */
struct LocalDateTime {
    int year = 0, month = 1, day = 1, hour = 0, minute = 0, second = 0, nanosecond = 0;

    /** `2026-07-14T16:46:25`, `2026-07-14T16:46`, `2026-07-14T16:46:25.020606Z`, `2026-07-14 16:46:25` ou `2026-07-14` ; faux si le texte n'est pas une date. */
    static bool parse(const std::string& text, LocalDateTime& out);
    /** L'heure de cet appareil, et l'heure universelle. */
    static LocalDateTime now();
    static LocalDateTime utc();
    static LocalDateTime of(std::chrono::system_clock::time_point t);

    /** Comme Kotlin : les secondes seulement si elles existent, puis 3, 6 ou 9 décimales. */
    std::string toString() const;
    /** Le jour seul : `2026-07-14`. */
    std::string date() const;
    /** L'instant, lu avec le fuseau de cet appareil. */
    std::chrono::system_clock::time_point instant() const;

    LocalDateTime plus(std::chrono::nanoseconds d) const;
    LocalDateTime plusDays(int days) const;
    LocalDateTime plusHours(int v) const { return plus(std::chrono::hours(v)); }
    LocalDateTime minusHours(int v) const { return plus(-std::chrono::hours(v)); }
    LocalDateTime plusMinutes(int v) const { return plus(std::chrono::minutes(v)); }
    LocalDateTime minusMinutes(int v) const { return plus(-std::chrono::minutes(v)); }

    /** Partout où un programme attend l'instant de la librairie standard. */
    operator std::chrono::system_clock::time_point() const { return instant(); }
    template <class R, class P>
    friend LocalDateTime operator+(const LocalDateTime& t, std::chrono::duration<R, P> d) { return t.plus(std::chrono::duration_cast<std::chrono::nanoseconds>(d)); }
    template <class R, class P>
    friend LocalDateTime operator-(const LocalDateTime& t, std::chrono::duration<R, P> d) { return t.plus(-std::chrono::duration_cast<std::chrono::nanoseconds>(d)); }
    friend std::chrono::duration<double> operator-(const LocalDateTime& a, const LocalDateTime& b) { return a.instant() - b.instant(); }
    friend std::chrono::duration<double> operator-(const LocalDateTime& a, std::chrono::system_clock::time_point b) { return a.instant() - b; }
    friend std::chrono::duration<double> operator-(std::chrono::system_clock::time_point a, const LocalDateTime& b) { return a - b.instant(); }

    int compare(const LocalDateTime& o) const;
    bool sameDay(const LocalDateTime& o) const { return year == o.year && month == o.month && day == o.day; }
    friend bool operator==(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) == 0; }
    friend bool operator!=(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) != 0; }
    friend bool operator<(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) < 0; }
    friend bool operator>(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) > 0; }
    friend bool operator<=(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) <= 0; }
    friend bool operator>=(const LocalDateTime& a, const LocalDateTime& b) { return a.compare(b) >= 0; }
};

/** L'instant écrit dans ce texte (heure de l'appareil) ; lève une erreur si aucun format connu ne convient. */
std::chrono::system_clock::time_point str2time(const std::string& text);
/** L'inverse, au format de `strftime`. */
std::string time2str(const std::chrono::system_clock::time_point& t, const std::string& format = DEFAULT_TIME_FORMAT);

} // namespace ai::tambo::tmodeler
