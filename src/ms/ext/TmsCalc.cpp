/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/ext/TmsCalc.h"

#include <map>

#include "model/TBaseModel.h"
#include "ms/data/TdataRows.h"

namespace ai::tambo::tmodeler::detail {

namespace {

/** `countDistinct` : ce calcul, tel qu'on l'écrit. */
std::string written(Top op) {
    switch (op) {
        case Top::Sum: return "sum";
        case Top::Avg: return "avg";
        case Top::Min: return "min";
        case Top::Max: return "max";
        case Top::Count: return "count";
        default: return "countDistinct";
    }
}

/** Refuse ce qui donnerait un résultat sans aucun sens. [op] : le calcul ; aucun : le champ sert de groupe. */
void allow(const Tmerge& all, const Tcite& f, Top op = Top::NONE) {
    all.key(f);                                             // un champ d'une variable de ce bloc, et d'aucune autre
    if (op == Top::Count) return;
    const BaseField& field = *f.field;
    const char* why = nullptr;
    if (field.isSecure()) why = "ce champ est chiffré, la base ne connaît pas sa valeur";
    else if (field.isGeo() || field.links()) why = "ce champ ne peut pas servir ici";
    else if (op == Top::Sum || op == Top::Avg) { if (!field.isNumeric()) why = "ce champ n'est pas un nombre"; }
    else if (op == Top::Max || op == Top::Min) { if (field.link() || field.isJson() || field.isMedia()) why = "ces valeurs ne se comparent pas"; }
    if (why) refuse(all.label(f) + (op == Top::NONE ? "" : "." + written(op) + "()") + " : " + why);
}

/** Une ligne par groupe ; pour un lien, avec l'objet cité. */
std::vector<CalcRow> read(Tmerge& all, const std::optional<Tcite>& group, const std::optional<Tx>& value, bool present = false) {
    const BaseField* by = group ? &group->attr->model() : nullptr;
    std::vector<CalcRow> r;
    KeysType keys;
    for (Tmerge::Row& row : all.values(group, value, present)) {
        if (const auto* key = std::get_if<std::int64_t>(&row.group)) if (by && by->link()) keys.push_back(*key);
        r.push_back({ std::move(row.group), std::move(row.value), by, nullptr });
    }
    if (keys.empty()) return r;
    std::map<std::int64_t, std::shared_ptr<TBaseModel>> found;
    for (auto& item : by->getTargetModel()->manager()->manyByKeys(keys)) found[item->_id.get()] = std::move(item);
    for (CalcRow& row : r) if (const auto* key = std::get_if<std::int64_t>(&row.group)) row.item = found[*key];
    return r;
}

bool paged(const StepSpec& s) { return !s.order.empty() || s.size != 0 || s.skip != 0; }

Tmerge merged(std::vector<TmergeStep> steps, const CalcSpec& spec) {
    steps[0].spec = spec;
    steps[0].filter = spec.filter;
    return Tmerge(std::move(steps));
}

} // namespace

std::vector<CalcRow> calculated(std::vector<TmergeStep> steps, const CalcSpec& spec, const BaseField& asked, const BaseField* origin) {
    Tmerge all = merged(std::move(steps), spec);
    if (!asked.hasAggr()) refuse("calc : la dernière expression doit être un calcul, comme " + all.label({ origin, asked.attr() }) + ".sum(), avg(), min(), max() ou count()");
    if (spec.group.empty() && paged(spec)) refuse("calc sans group ne rend qu'une valeur : order, size et skip n'y servent pas");
    allow(all, { asked.source(), asked.attr() }, asked.aggr());
    std::optional<Tcite> group;
    if (!spec.group.empty()) allow(all, *(group = spec.group.all()[0]));
    return read(all, group, Tx(&asked, Top::NONE));
}

std::vector<CalcRow> differing(std::vector<TmergeStep> steps, const CalcSpec& spec, const BaseField& asked, const BaseField* origin) {
    Tmerge all = merged(std::move(steps), spec);
    if (asked.hasAggr()) refuse("distinct attend un champ, pas un calcul");
    if (!spec.group.empty()) refuse("distinct rend déjà chaque valeur une seule fois : group n'y sert pas");
    const Tcite field{ origin, asked.attr() };
    allow(all, field);
    return read(all, field, std::nullopt, true);
}

std::int64_t counted(std::vector<TmergeStep> steps) {
    const StepSpec& spec = steps[0].spec;
    if (!spec.group.empty() || paged(spec)) refuse("count ne rend qu'un nombre : group, order, size et skip n'y servent pas (un compte par groupe : calc)");
    if (steps[0].filter.isAggr()) refuse("count : un calcul ne choisit pas des lignes");
    Tx rows;
    rows.script = "COUNT(*)";
    const std::vector<Tmerge::Row> all = Tmerge(std::move(steps)).values(std::nullopt, rows);
    const auto* n = all.empty() ? nullptr : std::get_if<std::int64_t>(&all[0].value);
    return n ? *n : 0;
}

} // namespace ai::tambo::tmodeler::detail
