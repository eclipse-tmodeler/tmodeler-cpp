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
#include <type_traits>
#include <variant>
#include <vector>

namespace ai::tambo::tmodeler {

/** Ce que contient une colonne : rien, un entier, un nombre à virgule ou un texte. Un booléen y est 1 ou 0. */
using Tany = std::variant<std::monostate, std::int64_t, double, std::string>;

/** Des clés ou des ids. */
using KeysType = std::vector<std::int64_t>;

inline bool absent(const Tany& v) { return v.index() == 0; }

/** La valeur telle que la base la garde. */
template <class V>
Tany cell(const V& v) {
    if constexpr (std::is_same_v<V, Tany>) return v;
    else if constexpr (std::is_same_v<V, std::nullptr_t> || std::is_same_v<V, std::monostate>) return Tany();
    else if constexpr (std::is_enum_v<V>) return Tany(static_cast<std::int64_t>(v));
    else if constexpr (std::is_integral_v<V>) return Tany(static_cast<std::int64_t>(v));
    else if constexpr (std::is_floating_point_v<V>) return Tany(static_cast<double>(v));
    else return Tany(std::string(v));
}

/** Un nombre à virgule en texte, toujours avec un point, quelle que soit la langue de l'appareil : `12.0`, `0.1`. */
std::string numberText(double v);

/** Le texte d'une valeur ; rien pour une valeur absente. */
std::string cellText(const Tany& v);

/** Un texte qui est un nombre en entier devient ce nombre ; sinon la valeur revient telle quelle. */
Tany asNumber(const Tany& v);

/** L'ordre de SQLite : les nombres avant les textes, les nombres par leur valeur, les textes caractère par caractère. */
int compareCells(const Tany& a, const Tany& b);

/** `LIKE` de SQLite : `%` = n'importe quoi, `_` = un caractère ; majuscule ou minuscule, c'est pareil de A à Z (mais « É » n'est pas « é »). */
bool likeText(const std::string& text, const std::string& pattern);

/** Une valeur dans un message : un texte est entre guillemets, une valeur absente se dit « rien ». */
std::string spokenCell(const Tany& v);

/** Une valeur dans une requête : texte entre apostrophes (celles du texte sont doublées), nombre tel quel. */
std::string sqlLiteral(const Tany& v);

} // namespace ai::tambo::tmodeler
