/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/ext/TmsMerge.h"

#include <algorithm>
#include <stdexcept>

#include "db/Tdb.h"
#include "field/advanced/ListFieldGb.h"
#include "field/advanced/ModelFieldGb.h"
#include "field/utils/TDeepLink.h"
#include "model/TBaseModel.h"
#include "ms/data/TmsAdapter.h"

namespace ai::tambo::tmodeler {

void refuse(const std::string& why) { throw std::invalid_argument(why); }

std::vector<Tx> StepSpec::orders() const { return order.empty() ? std::vector<Tx>() : order.parts(); }

TmergeStep::TmergeStep(const TmsGb& tms, bool resolve) : tms(tms), item(std::static_pointer_cast<TBaseModel>(tms.modelClass()->create())), resolve(resolve) { item->clazz(); }

Top TmergeStep::tie() const {
    const std::vector<Tx> all = spec.orders();
    return !all.empty() ? all.back().op : picks() ? Top::Desc : Top::Asc;
}

Tmerge::Tmerge(std::vector<TmergeStep> all) : _q(std::make_shared<Tquery>()) {
    _q->deepLink = false;
    _q->join = JoinType::LEFT;
    for (TmergeStep& s : all) {
        for (const Tcite& f : s.spec.on.all()) _asked.push_back(f);
        enter(std::move(s));
    }
}

void Tmerge::enter(TmergeStep step) {
    _q->items.push_back(step.item.get());
    _q->owned.push_back(step.item);
    _q->names.push_back("t" + std::to_string(_steps.size()));
    _steps.push_back(std::move(step));
}

// ---------------------------------------------------------------- la demande

void Tmerge::rows(int count, int skip, const TmsGb::Fresh& fresh, bool latest, std::int64_t only) {
    const std::vector<int> several = tables();
    const BaseField* first = &_steps[0].item->_id;
    if (only) _q->builder.where(placed(Tx(first, Top::Equal, Tany(only))).toScript());
    choose();
    std::vector<Tx> order;
    bool grouped = false;
    for (const TmergeStep& s : _steps) for (Tx& tx : s.spec.orders()) order.push_back(std::move(tx));
    // À égalité, l'ordre d'arrivée : une page ne montre jamais deux fois la même ligne, et n'en saute aucune.
    for (const TmergeStep& s : _steps) for (const Tcite& f : s.spec.group.all()) {
        _q->builder.addGroupBy(key(f));
        order.emplace_back(f.field, Top::Asc);
        grouped = true;
    }
    if (!grouped) {
        if (std::none_of(order.begin(), order.end(), [&](const Tx& tx) { return tx.field == first; })) order.emplace_back(first, !latest ? Top::Asc : order.empty() ? Top::Desc : order.back().op);
        for (const int i : several) order.emplace_back(&_steps[static_cast<std::size_t>(i)].item->_id, _steps[static_cast<std::size_t>(i)].tie());
    }
    sort(order);
    page(count, skip);

    std::vector<std::string> columns;
    for (std::size_t i = 0; i < _steps.size(); i++) columns.push_back(TmsCore::columns(classOf(static_cast<int>(i)), _q->names[i]));
    std::vector<TBaseModel*> parts(_steps.size(), nullptr);
    const int left = TDeepLink::left();
    ask(_q->builder.buildSQL(columns), [&](const Trow& row) {
        fresh(parts.data());
        int at = 0;
        for (std::size_t i = 0; i < parts.size(); i++) at = TmsAdapter::load(row, at, *parts[i], _steps[i].resolve, left);
    });
}

std::vector<Tmerge::Row> Tmerge::values(const std::optional<Tcite>& group, const std::optional<Tx>& value, bool present) {
    tables();
    choose();
    const StepSpec spec = _steps[0].spec;
    std::vector<Tvalue> asked;
    std::optional<Tcite> by;
    if (group) by = target(*group);
    std::optional<Tx> what = value;
    if (what && what->aggr == Top::CountDistinct) {
        const Tcite f = target({ what->field, what->attr });
        what->field = f.field;
        what->attr = f.attr;
    }
    if (by) {
        if (present) _q->builder.where(placed(!by->field->isNull()).toScript());
        _q->builder.addGroupBy(key(*by));
        std::vector<Tx> order = spec.orders();
        order.emplace_back(by->field, Top::Asc);
        sort(order);
        asked.push_back({ "g", placed(Tx(by->field, Top::NONE)), by->field->getType() });
    }
    page(spec.size, spec.skip);
    if (what) asked.push_back({ "v", placed(*what), TFtype::REAL });
    _q->builder.values(asked);

    std::vector<Row> all;
    ask(_q->builder.buildSQL(), [&](const Trow& row) {
        Row r;
        if (by) r.group = row.cell(0);
        if (what) r.value = row.cell(by ? 1 : 0);
        all.push_back(std::move(r));
    });
    return all;
}

/**
 * Ce qui distingue une valeur d'une autre : le champ lui-même ; pour un lien, la clé locale de l'objet, dont la table est jointe.
 * Le même objet peut être cité par son id du serveur et par sa clé locale : il ne compte qu'une fois.
 */
Tcite Tmerge::target(const Tcite& f) {
    key(f);                                                 // refuse un champ qui n'est à aucune variable, avant de le lire
    if (!f.field->link()) return f;
    const TmsGb* tms = f.field->getTargetModel()->manager();
    if (!tms) refuse(label(f) + " : le modèle de ce lien est inconnu");
    if (tms->db() != _steps[0].tms.db()) refuse(label(f) + " : l'objet cité est dans une autre base");
    tms->ready();
    const int by = _q->owner(f.field);
    enter(TmergeStep(*tms));
    add(static_cast<int>(_steps.size()) - 1, { f, by, false });
    const BaseField* id = &_steps.back().item->_id;
    return { id, id->attr() };
}

/** Les filtres : sur les lignes, ou sur les groupes si c'est un calcul. */
void Tmerge::choose() {
    for (std::size_t i = 0; i < _steps.size(); i++) {
        if (_steps[i].filter.empty()) continue;
        for (const Tx& tx : _steps[i].filter.parts()) {
            if (tx.isAggr()) _q->builder.having(placed(tx));
            else if (i == 0 || !_steps[i].picks()) _q->builder.where(placed(tx).toScript());
        }
    }
}

void Tmerge::page(int count, int skip) {
    if (count > 0 || skip > 0) _q->builder.limit(count > 0 ? count : -1).offset(skip);
}

void Tmerge::sort(const std::vector<Tx>& all) {
    std::vector<Tx> order;
    for (const Tx& tx : all) order.push_back(placed(tx));
    _q->builder.sort(order);
}

void Tmerge::ask(const std::string& sql, const std::function<void(const Trow&)>& each) const {
    if (!_steps[0].tms.db()->executeQuery(sql, {}, each)) refuse("la base a refusé cette demande : " + sql);
}

// ---------------------------------------------------------------- les tables

/** Réunit les tables ; rend les étapes qui peuvent avoir plusieurs lignes pour une seule. */
std::vector<int> Tmerge::tables() {
    for (const Tcite& f : _asked) key(f);
    const std::shared_ptr<Tdb> base = _steps[0].tms.db();
    const int n = static_cast<int>(_steps.size());
    for (int i = 0; i < n; i++) if (_steps[static_cast<std::size_t>(i)].tms.db() != base) refuse(name(0) + " et " + name(i) + " ne sont pas dans la même base : une fusion n'en lit qu'une");
    for (const TmergeStep& s : _steps) s.tms.ready();
    _q->builder.from(classOf(0).modelName(), _q->names[0]);
    std::vector<int> several;
    for (int i = 1; i < n; i++) if (add(i, link(i))) several.push_back(i);
    if (!_asked.empty()) refuse("on = " + label(_asked[0]) + " : ce n'est pas un lien entre les modèles de cette fusion");
    return several;
}

bool Tmerge::add(int i, const Link& link) {
    const TmergeStep& step = _steps[static_cast<std::size_t>(i)];
    const std::string &mine = _q->names[static_cast<std::size_t>(i)], &other = _q->names[static_cast<std::size_t>(link.other)], &column = link.by.attr->name;
    // Un lien vers un objet connu du serveur garde son id ; vers un objet pas encore envoyé, sa clé locale en négatif.
    const std::vector<Tlink> links = link.inside
        ? std::vector<Tlink>{ { column, other + ".id", 1 }, { column, other + "._id", -1 } }
        : std::vector<Tlink>{ { "id", other + "." + column, 1 }, { "_id", other + "." + column, -1 } };
    const std::string& table = classOf(i).modelName();
    if (!step.picks()) { _q->builder.join(JoinType::LEFT, table, mine, links); return link.inside; }
    Tpick pick;
    if (!step.filter.empty()) for (const Tx& tx : step.filter.parts()) if (!tx.isAggr()) pick.where.push_back(placed(tx));
    for (const Tx& tx : step.spec.orders()) pick.order.push_back(placed(tx));
    pick.order.push_back(placed(Tx(&step.item->_id, step.tie())));
    if (step.spec.size > 0) pick.limit = step.spec.size;
    pick.skip = step.spec.skip;
    _q->builder.join(pick.where.empty() ? JoinType::LEFT : JoinType::INNER, table, mine, links, &pick);
    return link.inside;
}

Tmerge::Link Tmerge::link(int i) {
    std::vector<Link> all;
    for (int j = 0; j < i; j++) {
        for (const Tcite& f : between(j, i)) all.push_back({ f, j, false });
        for (const Tcite& f : between(i, j)) all.push_back({ f, j, true });
    }
    if (all.empty()) {
        std::string through, others;
        for (int j = 0; j < i; j++) {
            if (through.empty()) through = list(j, i);
            if (through.empty()) through = list(i, j);
            others += (j ? ", " : "") + name(j);
        }
        if (through.empty()) refuse(name(i) + " n'a aucun lien avec " + others);
        refuse(name(i) + " n'est lié à " + others + " que par une liste (" + through + ") : la fusion ne suit pas encore les listes");
    }
    // Demandé, un lien vers un modèle qui est là deux fois va au plus proche : personne → ses équipiers → les leurs.
    for (auto asked = _asked.begin(); asked != _asked.end(); ++asked)
        for (auto l = all.rbegin(); l != all.rend(); ++l) if (l->by.field == asked->field) {
            const Link chosen = *l;
            _asked.erase(asked);
            return chosen;
        }
    if (all.size() > 1) {
        std::vector<std::string> names;
        for (const Link& l : all) names.push_back(label(l.by));
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        std::string text;
        for (const std::string& s : names) text += (text.empty() ? "" : ", ") + s;
        refuse(name(i) + " a " + std::to_string(names.size()) + " liens possibles : " + text + ". Précise lequel avec on = …");
    }
    return all[0];
}

/** Les champs de l'étape [a] qui désignent un objet du modèle de l'étape [b]. */
std::vector<Tcite> Tmerge::between(int a, int b) const {
    std::vector<Tcite> all;
    const TBaseModel& item = *_steps[static_cast<std::size_t>(a)].item;
    for (const Tattr* f : classOf(a).links()) {
        const BaseField& field = f->of(item);
        if (field.link() && !field.isCoreField() && field.getTargetModel()->modelName() == classOf(b).modelName()) all.push_back({ &field, f });
    }
    return all;
}

/** La liste de liens par laquelle l'étape [a] cite le modèle de l'étape [b] ; vide s'il n'y en a pas. */
std::string Tmerge::list(int a, int b) const {
    const TBaseModel& item = *_steps[static_cast<std::size_t>(a)].item;
    for (const Tattr* f : classOf(a).lists()) {
        const BaseField& field = f->of(item);
        if (!field.isCoreField() && field.getTargetModel() && field.getTargetModel()->modelName() == classOf(b).modelName()) return label({ &field, f });
    }
    return "";
}

// ---------------------------------------------------------------- les noms

/** Un champ qui n'est à aucune variable du bloc. */
static std::string stray(const Tattr* f) {
    if (!f) refuse("un champ de ce bloc n'est pas celui d'une de ses variables (pour sa valeur : .get())");
    refuse(f->name + " : ce champ n'est pas celui d'une variable de ce bloc (pour sa valeur : " + f->name + ".get())");
}

std::string Tmerge::key(const Tcite& f) const { return _q->column(f.field, f.attr, stray); }
Tx Tmerge::placed(const Tx& tx) const { return _q->placed(tx, stray); }

/** Le nom d'un modèle dans un message ; numéroté s'il est là plusieurs fois : « Personne 2 ». */
std::string Tmerge::name(int i) const {
    int same = 0, rank = 0;
    for (std::size_t j = 0; j < _steps.size(); j++) if (classOf(static_cast<int>(j)).modelName() == classOf(i).modelName()) {
        same++;
        if (static_cast<int>(j) <= i) rank++;
    }
    return classOf(i).name() + (same > 1 ? " " + std::to_string(rank) : "");
}

std::string Tmerge::label(const Tcite& f) const {
    const int i = _q->owner(f.field);
    return (i < 0 ? "" : name(i) + ".") + (f.attr ? f.attr->name : "?");
}

} // namespace ai::tambo::tmodeler
