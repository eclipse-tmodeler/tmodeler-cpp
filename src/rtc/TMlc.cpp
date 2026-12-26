/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "rtc/TMlc.h"
#include <algorithm>
#include <cctype>
#include "core/Json.h"

namespace ai::tambo::tmodeler {

const std::vector<std::string> TMlc::LANGS = { "fr", "en", "es", "pt", "de" };
const std::string TMlc::DEFAULT = "en";

namespace {

std::string trimmed(const std::string& s) {
    const auto space = [](unsigned char c) { return std::isspace(c) != 0; };
    const auto from = std::find_if_not(s.begin(), s.end(), space);
    const auto to = std::find_if_not(s.rbegin(), std::string::const_reverse_iterator(from), space).base();
    return std::string(from, to);
}

/** Le texte rangé sous cette clé ; vide s'il n'y en a pas, ou si le contenu est illisible. */
std::string part(const std::string& i18n, const std::string& key) {
    const Json all = Json::parse(i18n, nullptr, false);
    if (!all.is_object()) return "";
    const auto it = all.find(key);
    return it != all.end() && it->is_string() ? it->get<std::string>() : "";
}

} // namespace

std::string TMlc::langOf(const std::string& code) {
    std::string c = trimmed(code).substr(0, 2);
    std::transform(c.begin(), c.end(), c.begin(), [](unsigned char x) { return static_cast<char>(std::tolower(x)); });
    return std::find(LANGS.begin(), LANGS.end(), c) != LANGS.end() ? c : DEFAULT;
}

std::string TMlc::langOfText(const std::string& i18n) { return part(i18n, "_lang"); }

std::string TMlc::text(const std::string& original, const std::string& i18n, const std::string& lang, bool vo) {
    if (vo) return original;
    const std::string target = langOf(lang);
    if (langOfText(i18n) == target) return original;
    const std::string found = part(i18n, target);
    return trimmed(found).empty() ? original : found;
}

bool TMlc::translated(const std::string& original, const std::string& i18n, const std::string& lang, bool vo) {
    return !vo && text(original, i18n, lang) != original;
}

} // namespace ai::tambo::tmodeler
