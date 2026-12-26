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
 * Un lien d'une table vers une autre, et ce que devient sa ligne quand l'objet cité est supprimé.
 * [action] : CASCADE, SET NULL, SET DEFAULT, RESTRICT ou NO ACTION ; [state] : ses lignes ont un état local (`_state`).
 */
struct TtableLink {
    std::string table, column, target, action;
    bool state = false;

    static constexpr const char* CASCADE = "CASCADE";
    static constexpr const char* RESTRICT = "RESTRICT";
    static constexpr const char* NO_ACTION = "NO ACTION";
    static constexpr const char* SET_DEFAULT = "SET DEFAULT";

    /** Le nom de la table que crée ce texte. */
    static std::string tableOf(const std::string& script);
    /** Les liens écrits dans le texte `CREATE TABLE` d'une table. */
    static std::vector<TtableLink> read(const std::string& script);
};

} // namespace ai::tambo::tmodeler
