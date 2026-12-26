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

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../core/Tany.h"
#include "../base/TFtype.h"
#include "Top.h"

namespace ai::tambo::tmodeler {

class BaseField;
class Tattr;
class TobGb;

/**
 * Une condition, un tri ou un calcul : `r.length > 5 && r.city == "Douala"`, `-r.length`, `o.total.sum() > 45.0`.
 * Elle possède tout ce qu'elle contient : une lambda peut la rendre, une requête peut la garder. Les adresses de champs
 * qu'elle porte ne servent qu'à reconnaître la variable citée, ou à lire l'objet qu'une règle est en train de vérifier.
 */
class Tx {
public:
    enum class Type { WHERE, JOIN, AGGR };
    /** Donne ce que contient la colonne d'un champ ; `key` est le nom de cette colonne dans la requête (vide pour une règle). */
    using Read = std::function<Tany(const BaseField& field, const std::string& key)>;

    const BaseField* field = nullptr;
    /** Le même, tel que sa classe le décrit : son nom reste connu quand l'objet n'est plus là. */
    const Tattr* attr = nullptr;
    Top op = Top::NONE;
    /** La valeur comparée, telle que la colonne la garde. */
    Tany value;
    /** Les valeurs de `into`. */
    std::vector<Tany> values;
    /** L'autre champ de `p.price < p.cost`. */
    const BaseField* other = nullptr;
    /** L'objet de `o.customer == c` : une variable de la même requête, ou un objet déjà en main ([value] porte alors sa clé). */
    const TobGb* item = nullptr;
    /** La forme comparée d'une condition géographique, telle que la base la lit : `ST_GeomFromText('POINT(…)', 4326)`. */
    std::string geoValue;
    /** Les colonnes, une fois la condition rangée dans une requête : `shop_Order.total`, `t0.total`. */
    std::string fieldKey, valueKey;
    /** Calcul appliqué au champ (`o.total.sum() > 45.0`) : [field] reste le champ de la variable. */
    Top aggr = Top::NONE;
    /** Calcul géographique appliqué au champ : `ST_Distance(%, ST_GeomFromText('…', 4326))`, où `%` est la colonne. */
    std::string script;
    std::shared_ptr<const Tx> v1, v2;
    Type type = Type::WHERE;

    Tx() = default;
    Tx(const BaseField* field, Top op, Tany value = Tany());
    Tx(const BaseField* field, Top op, const BaseField& other);
    Tx(const BaseField* field, Top op, std::vector<Tany> values);

    friend Tx operator&&(Tx a, Tx b);
    friend Tx operator||(Tx a, Tx b);
    friend Tx operator!(Tx a);

    /** Elle ne demande rien. */
    bool empty() const { return op == Top::NONE && aggr == Top::NONE; }
    bool isAggr() const { return aggr != Top::NONE || (v1 && v1->isAggr()) || (v2 && v2->isAggr()); }
    /** Une condition ou un tri géographique : seule une base qui sait le faire peut répondre. */
    bool isGeo() const { return !geoValue.empty() || (op != Top::IsNull && !script.empty()) || (v1 && v1->isGeo()) || (v2 && v2->isGeo()); }
    bool isGeoOp() const;

    std::string opToString() const { return ::ai::tambo::tmodeler::opToString(op); }
    /** Le texte SQL ; les colonnes doivent être connues ([bind], [on]). */
    std::string toScript() const;
    std::string toString() const { return toScript(); }
    /** Ce que lit la requête : la colonne du champ, ou son calcul (`SUM(t.total)`, `COUNT(DISTINCT t.city)`). */
    std::string column() const;

    /** La même condition, chaque feuille passée par [f] : c'est ainsi qu'une requête y range ses colonnes. */
    Tx map(const std::function<void(Tx& leaf)>& f) const;
    /** La même condition, dont tous les champs sont des colonnes de [table]. */
    Tx on(const std::string& table) const;
    /** « a et b et c » : trois morceaux. Pour un tri, `+o.note && -o.total` : deux critères. */
    std::vector<Tx> parts() const;
    /** Les champs que cite la condition, chacun une fois, dans l'ordre où ils sont écrits. */
    std::vector<const BaseField*> fields() const;

    /**
     * Jugée en mémoire, sans base de données, avec les réponses de SQLite : vrai, faux, ou rien quand on ne peut pas dire
     * (une valeur manque, ou la condition demande un calcul de la base).
     */
    std::optional<bool> test(const Read& read) const;
    std::optional<bool> test() const;
    /** En clair, pour un message : `price >= 0`, `(currency = "XAF" ou currency = "EUR")`, `start absent`. */
    std::string readable() const;

private:
    std::optional<bool> single(const Read& read) const;
    std::string listed() const;
    std::string spoken() const;
};

/** `a && b` pour des conditions qui arrivent une par une : la première peut être vide. */
Tx operator&&(Tx a, Tx b);
Tx operator||(Tx a, Tx b);
Tx operator!(Tx a);

/** [v] dans une colonne de ce type : dans une colonne de nombres, « 12 » est le nombre 12 ; dans une colonne de textes, 12 est le texte « 12 ». */
Tany stored(TFtype type, const Tany& v);

/** `ST_Distance(…) DESC` : le calcul, et le sens. */
std::pair<std::string, std::string> splitOrder(const std::string& text);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::operation {
    using ::ai::tambo::tmodeler::Tx;
}
