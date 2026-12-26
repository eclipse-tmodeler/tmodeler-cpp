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

#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../../field/base/TFtype.h"
#include "../../field/operation/Tx.h"
#include "JoinType.h"

namespace ai::tambo::tmodeler {

struct SelectClause { std::vector<std::string> columns; bool distinct = false; };
struct WhereCondition { std::string column, op, value; };
struct JoinClause { std::string type, table, on; };
struct OrderByClause { std::vector<std::string> columns; };

/** `column` de la table ajoutée = [sign] × [key], une colonne d'une table déjà là. Une clé locale est rangée négative dans un lien. */
struct Tlink { std::string column, key; int sign = 1; };

/** Quelques lignes de la table ajoutée pour chaque ligne : celles qui passent [where], dans l'ordre [order] ; [limit] au plus (négatif : toutes) après en avoir passé [skip]. */
struct Tpick { std::vector<Tx> where, order; int limit = -1, skip = 0; };

/** Une valeur rendue sous le nom [name] : le calcul que porte [tx] (`SUM(t0.total)`), ou sa colonne s'il n'y en a pas. */
struct Tvalue { std::string name; Tx tx; TFtype type = TFtype::TEXT; };

/** Le texte SQL d'une requête, morceau par morceau. */
class TFilterBuilder {
public:
    // ------------------------------------------------------------ ce qu'elle rend
    TFilterBuilder& select(const SelectClause& clause);
    TFilterBuilder& addSelect(const std::string& column);
    TFilterBuilder& addSelect(const SelectClause& clause);
    TFilterBuilder& distinct(bool v = true) { _distinct = v; return *this; }
    TFilterBuilder& clearSelect();
    TFilterBuilder& backupSelect();
    TFilterBuilder& restoreSelect();
    /** Ces valeurs, au lieu des colonnes d'un modèle. */
    TFilterBuilder& values(const std::vector<Tvalue>& all);

    // ------------------------------------------------------------ où elle les lit
    TFilterBuilder& from(const std::string& table) { return from(table, table); }
    /** La première table, nommée [name] dans toute la requête : la même table peut alors y être deux fois. */
    TFilterBuilder& from(const std::string& table, const std::string& name);
    TFilterBuilder& joins(const std::vector<JoinClause>& all);
    TFilterBuilder& join(JoinType type, const std::string& table, const std::string& on) { return join(type, table, table, on, on); }
    /** La même, nommée [name] ; [server] : ce que devient [on] dans le texte envoyé au serveur, dont les tables n'ont que des ids. */
    TFilterBuilder& join(JoinType type, const std::string& table, const std::string& name, const std::string& on, const std::string& server);
    /**
     * La table [table], nommée [name], ajoutée par ses liens avec une table déjà là. La colonne de cette table reste seule de son côté
     * (`t1._id = -t0.product`) : la base passe alors par son index. [pick] : quelques lignes seulement, choisies pour chaque ligne.
     */
    TFilterBuilder& join(JoinType type, const std::string& table, const std::string& name, const std::vector<Tlink>& links, const Tpick* pick = nullptr);
    /** Une table porte déjà ce nom dans la requête. */
    bool has(const std::string& name) const;

    // ------------------------------------------------------------ lesquelles
    TFilterBuilder& where(const Tx& tx);
    TFilterBuilder& where(const std::string& condition) { return where(condition, condition); }
    TFilterBuilder& where(const std::string& condition, const std::string& server);
    TFilterBuilder& where(const std::vector<WhereCondition>& conditions);
    TFilterBuilder& groupBy(const std::vector<std::string>& columns) { _groupBy = columns; return *this; }
    TFilterBuilder& addGroupBy(const std::string& column) { _groupBy.push_back(column); return *this; }
    /** Des conditions sur des calculs : toutes doivent être vraies. */
    TFilterBuilder& having(const Tx& tx) { return having(tx.toScript()); }
    TFilterBuilder& having(const std::string& condition);

    // ------------------------------------------------------------ dans quel ordre, et combien
    /** Le tri, un critère après l'autre. Une distance devient une colonne du résultat (`__distance`), et le tri se fait sur elle. */
    TFilterBuilder& sort(const std::vector<Tx>& all);
    TFilterBuilder& orderBy(const OrderByClause& clause) { _orderBy = clause.columns; return *this; }
    TFilterBuilder& orderBy(const std::string& column) { _orderBy.push_back(column); return *this; }
    TFilterBuilder& limit(int max) { _limit = max; return *this; }
    TFilterBuilder& offset(int skip) { if (skip > 0) _offset = skip; return *this; }

    std::string buildSQL() const { return build(nullptr, false); }
    /** Le même, avec ces colonnes si la requête n'en demande pas elle-même : une par objet à lire, dans l'ordre d'arrivée. */
    std::string buildSQL(const std::vector<std::string>& columns) const { return build(&columns, false); }
    /** Le texte pour le serveur. */
    std::string build4server() const { return build(nullptr, true); }

private:
    std::string build(const std::vector<std::string>* columns, bool server) const;
    std::string arrivalOrder() const;

    struct Join { std::string type, table, name, on, server; };
    struct Where { std::string text, server; };
    std::vector<std::string> _select, _extra;               // demandé, et ajouté pour un tri
    std::optional<std::pair<std::vector<std::string>, bool>> _saved;
    std::string _table, _name;
    std::vector<Join> _joins;
    std::vector<Where> _where;
    std::vector<std::string> _groupBy, _orderBy;
    std::string _having;
    std::optional<int> _limit;
    int _offset = 0;
    bool _distinct = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::filter {
    using ::ai::tambo::tmodeler::JoinClause;
    using ::ai::tambo::tmodeler::OrderByClause;
    using ::ai::tambo::tmodeler::SelectClause;
    using ::ai::tambo::tmodeler::TFilterBuilder;
    using ::ai::tambo::tmodeler::WhereCondition;
}
