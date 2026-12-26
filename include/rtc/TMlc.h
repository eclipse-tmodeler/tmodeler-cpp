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

#include <string>
#include <vector>

namespace ai::tambo::tmodeler {

/**
 * La communication multilingue, côté application : quel texte montrer.
 *
 * Le serveur garde l'original et ses traductions (`i18n` = `{"en": "…", "_lang": "fr"}`). L'application montre la traduction dans la langue
 * du lecteur, ou l'original (VO) : `TMlc::text(comment.content.get(), comment.i18n.get(), "en")`.
 */
class TMlc {
public:
    static const std::vector<std::string> LANGS;
    static const std::string DEFAULT;

    /** La langue servie pour cette langue déclarée : elle-même, sinon l'anglais. */
    static std::string langOf(const std::string& code);
    /** La langue d'origine du texte ; vide si elle n'est pas encore connue. */
    static std::string langOfText(const std::string& i18n);
    /** Le texte montré à ce lecteur est-il une traduction ? */
    static bool translated(const std::string& original, const std::string& i18n, const std::string& lang, bool vo = false);
    /** Le texte à montrer : la traduction dans [lang] si elle existe et si [vo] est faux, sinon l'original. */
    static std::string text(const std::string& original, const std::string& i18n, const std::string& lang, bool vo = false);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::rtc {
    using ::ai::tambo::tmodeler::TMlc;
}
