/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "field/advanced/BoolField.h"
#include "field/advanced/EnumsField.h"
#include "field/advanced/JsonField.h"
#include "field/advanced/TimeField.h"

namespace ai::tambo::tmodeler {

// ------------------------------------------------------------ oui ou non

bool BoolField::fromColumn(const Tany& cell) const {
    if (auto i = std::get_if<std::int64_t>(&cell)) return *i == 1;
    if (auto d = std::get_if<double>(&cell)) return *d == 1.0;
    const std::string s = cellText(cell);
    return s == "1" || s == "true";
}

void BoolField::setValue(Tany v) {
    if (!_secured && !absent(v) && v.index() != 1) {
        const std::string s = cellText(v);
        v = s == "true" ? Tany(std::int64_t(1)) : s == "false" ? Tany(std::int64_t(0)) : asNumber(v);
        if (const double* d = std::get_if<double>(&v)) v = static_cast<std::int64_t>(*d);
        else if (v.index() == 3) v = Tany();
    }
    _value = std::move(v);
}

// ------------------------------------------------------------ énumérations

std::vector<std::string> enumNames(const char* text) {
    std::vector<std::string> r(1);
    for (const char* p = text; *p; p++) {
        if (*p == ',') r.emplace_back();
        else if (*p == ':') r.back().clear();                     // `Role::GUEST` : ce qui suit le dernier `::`
        else if (*p != ' ' && *p != '\n' && *p != '\t') r.back() += *p;
    }
    if (r.back().empty()) r.pop_back();
    return r;
}

std::vector<std::string> codesOf(const std::string& text) {
    std::vector<std::string> r;
    const Json all = Json::parse(text, nullptr, false);
    if (all.is_array()) {
        for (const Json& v : all) if (v.is_string()) r.push_back(v.get<std::string>());
        return r;
    }
    std::string s;
    auto take = [&] {
        const std::size_t from = s.find_first_not_of(" \t\r\n\"[]"), to = s.find_last_not_of(" \t\r\n\"[]");
        if (from != std::string::npos) r.push_back(s.substr(from, to - from + 1));
        s.clear();
    };
    for (char c : text) if (c == ',') take(); else s += c;
    take();
    return r;
}

std::string codesText(const std::vector<std::string>& codes) {
    return Json(codes.empty() ? Json::array() : Json(codes)).dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::size_t placeOf(int index, std::size_t size) {
    const std::int64_t at = index >= 0 ? index : static_cast<std::int64_t>(size) + index;
    if (at < 0 || at >= static_cast<std::int64_t>(size)) throw std::out_of_range("TModeler : la liste a " + std::to_string(size) + " élément(s), pas de place " + std::to_string(index) + ".");
    return static_cast<std::size_t>(at);
}

// ------------------------------------------------------------ dates

namespace {

std::string pad(int v, int width) {
    char b[24];
    std::snprintf(b, sizeof b, "%0*d", width, v);
    return b;
}

} // namespace

Tany TimeField::column(const std::string& text) const {
    LocalDateTime t;
    return text.empty() ? Tany() : LocalDateTime::parse(text, t) ? column(t) : Tany(text);
}

LocalDateTime TimeField::fromColumn(const Tany& cell) const {
    LocalDateTime t;
    if (auto s = std::get_if<std::string>(&cell)) LocalDateTime::parse(*s, t);
    return t;
}

void TimeField::setValue(Tany v) {
    if (!absent(v) && v.index() != 3) v = cellText(v);
    if (auto s = std::get_if<std::string>(&v); s && s->empty()) v = Tany();          // pas de date : rien, jamais un texte vide
    _value = std::move(v);
}

bool TimeField::exists() const {
    LocalDateTime t;
    const Tany v = clearValue();
    auto s = std::get_if<std::string>(&v);
    return s && LocalDateTime::parse(*s, t);
}

void TimeField::set(const std::string& text) {
    LocalDateTime t;
    if (LocalDateTime::parse(text, t)) set(t);
    else blank();
}

std::string TimeField::absolute(const LocalDateTime& t, Unit min, Unit max) const {
    std::string r;
    auto dash = [&] { if (!r.empty()) r += '-'; };
    if (min <= Unit::YEAR) r += pad(t.year, 4);
    if (min <= Unit::MONTH && max >= Unit::MONTH) { dash(); r += pad(t.month, 2); }
    if (min <= Unit::DAY && max >= Unit::DAY) { dash(); r += pad(t.day, 2); }
    if (settings().dateOnly || max < Unit::HOUR) return r;
    r += ' ' + pad(t.hour, 2);
    if (max >= Unit::MINUTE) r += ':' + pad(t.minute, 2);
    if (max >= Unit::SECOND) r += ':' + pad(t.second, 2);
    if (max >= Unit::MICROSECOND && t.nanosecond) r += '.' + pad(t.nanosecond / 1000, 6);
    return r;
}

std::string TimeField::toString(Unit min, Unit max, Context context) const {
    if (!exists()) return "";
    const LocalDateTime t = get(), today = now();
    if (context == Context::CHAT || context == Context::CALENDAR) {
        if (t.sameDay(today)) return context == Context::CHAT ? pad(t.hour, 2) + ":" + pad(t.minute, 2) : "Aujourd'hui";
        if (t.sameDay(today.plusDays(-1))) return "Hier";
        if (t.sameDay(today.plusDays(1))) return "Demain";
        return absolute(t, Unit::YEAR, context == Context::CHAT ? Unit::MINUTE : Unit::DAY);
    }
    if (context == Context::SOCIAL && !settings().dateOnly) {
        const auto s = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now() - t.instant()).count();
        if (s < 10) return "À l'instant";
        if (s < 60) return "Il y a " + std::to_string(s) + "s";
        if (s < 3600) return "Il y a " + std::to_string(s / 60) + " min";
        if (s < 86400) return "Il y a " + std::to_string(s / 3600) + " h";
        if (s < 2 * 86400) return "Hier";
        if (s < 7 * 86400) return "Il y a " + std::to_string(s / 86400) + " jours";
    }
    return context == Context::SOCIAL ? absolute(t, Unit::YEAR, Unit::DAY) : absolute(t, min, max);
}

std::string TimeField::toString(const std::optional<LocalDateTime>& t) {
    if (!t) return " - - - ";
    const std::string time = std::to_string(t->hour) + ":" + pad(t->minute, 2);
    return t->sameDay(now()) ? time : std::to_string(t->day) + "/" + std::to_string(t->month) + " " + time;
}

// ------------------------------------------------------------ JSON

Tany JsonField::column(const Json& v) const { return Tany(v.dump(-1, ' ', false, Json::error_handler_t::replace)); }

Json JsonField::fromColumn(const Tany& cell) const {
    auto s = std::get_if<std::string>(&cell);
    Json v = s ? Json::parse(*s, nullptr, false) : Json();
    return v.is_discarded() ? Json() : v;
}

void JsonField::setValue(Tany v) { _value = absent(v) ? Tany(std::string()) : v.index() == 3 ? std::move(v) : Tany(cellText(v)); }

bool JsonField::empty() const {
    const Json v = get();
    return v.is_null() || ((v.is_object() || v.is_array()) && v.empty());
}

std::string JsonField::str(int indent) const { return indent > 0 ? pretty(indent) : cellText(clearValue()); }

Json JsonField::get(const std::string& key) const {
    const Json all = get();
    return all.is_object() && all.contains(key) ? all.at(key) : Json();
}

Json JsonField::get(int index) const {
    const Json all = get();
    return all.is_array() && index >= 0 && static_cast<std::size_t>(index) < all.size() ? all.at(static_cast<std::size_t>(index)) : Json();
}

JsonField& JsonField::put(const std::string& key, const Json& value) {
    Json all = get();
    if (!all.is_object()) all = Json::object();
    all[key] = value;
    set(all);
    return *this;
}

bool JsonField::containsKey(const std::string& key) const {
    const Json all = get();
    return all.is_object() && all.contains(key);
}

JsonField& JsonField::remove(const std::string& key) {
    Json all = get();
    if (all.is_object() && all.erase(key)) set(all);
    return *this;
}

std::vector<std::string> JsonField::keys() const {
    std::vector<std::string> r;
    const Json all = get();
    if (all.is_object()) for (const auto& v : all.items()) r.push_back(v.key());
    return r;
}

std::vector<Json> JsonField::values() const {
    std::vector<Json> r;
    const Json all = get();
    if (all.is_object() || all.is_array()) for (const Json& v : all) r.push_back(v);
    return r;
}

JsonField& JsonField::merge(const JsonField& other) {
    Json all = get();
    all.merge_patch(other.get());
    set(all);
    return *this;
}

JsonField& JsonField::add(const Json& value) { return addAll(std::vector<Json>(1, value)); }

JsonField& JsonField::addAll(const std::vector<Json>& values) {
    Json all = get();
    if (!all.is_array()) all = Json::array();
    for (const Json& v : values) all.push_back(v);
    set(all);
    return *this;
}

bool JsonField::containsValue(const Json& value) const {
    const Json all = get();
    return all.is_array() && std::find(all.begin(), all.end(), value) != all.end();
}

JsonField& JsonField::remove(int index) {
    Json all = get();
    if (all.is_array() && index >= 0 && static_cast<std::size_t>(index) < all.size()) {
        all.erase(static_cast<std::size_t>(index));
        set(all);
    }
    return *this;
}

JsonField& JsonField::remove(const Json& value) {
    Json all = get();
    if (!all.is_array()) return *this;
    const auto it = std::find(all.begin(), all.end(), value);
    if (it == all.end()) return *this;
    all.erase(it);
    set(all);
    return *this;
}

} // namespace ai::tambo::tmodeler
