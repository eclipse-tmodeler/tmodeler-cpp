/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TdataChecker.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <unordered_set>
#include "core/Log.h"
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "ms/data/TdataRows.h"

namespace ai::tambo::tmodeler {

namespace {

using Names = std::vector<std::string>;
using Values = std::vector<Tany>;

/** Un objet, vu comme la ligne qu'il va donner. */
struct Line {
    TBaseModel* item;
    std::int64_t key;                               // 0 : un objet neuf
    std::map<std::string, Tany> row;                // ce que la base a déjà, lu seulement si l'objet ne dit pas tout
    bool complete = false;
    std::vector<std::string> broken, refused;       // règles violées ; ce que la base refuserait
};

struct Condition { const Trule* rule; Tx tx; };

/** 12 et 12.0 sont la même valeur. */
Tany plain(Tany v) {
    if (const auto* d = std::get_if<double>(&v)) if (*d == std::trunc(*d) && std::abs(*d) < 9e18) return static_cast<std::int64_t>(*d);
    return v;
}

class Checker {
public:
    Checker(const TmsGb& tms, const TmsGb::Items& items, const Tcontent& content, std::shared_ptr<const TmsRules::All> rules)
        : _tms(tms), _class(*tms.modelClass()), _model(_class.name()), _items(items), _content(content), _rules(std::move(rules)), _table(tms.db()->table(tms.name())) {
        for (TBaseModel* item : items) {
            _lines.emplace_back();
            _lines.back().item = item;
            _lines.back().key = item->_id.get();
        }
    }

    TmsGb::Items run(bool fromServer) {
        for (Line& line : _lines) {
            for (const Tattr* a : _content.required) if (writes(line, *a) && absent(value(line, *a))) line.refused.push_back(_model + "." + a->name + " : valeur obligatoire");
            for (const Tattr* a : _content.ruled) {
                if (!writes(line, *a)) continue;
                BaseField& field = a->of(*line.item);
                for (const Trule& rule : field.rules()) {
                    Tx tx;
                    if (!made(rule, &field, tx)) continue;
                    const std::string why = broken(rule, tx, line);
                    if (!why.empty()) line.broken.push_back(_model + "." + said(line, *a) + " : règle " + why);
                }
            }
        }
        std::vector<Names> groups;
        std::vector<std::vector<Condition>> conditions(_lines.size());
        if (_rules) {
            for (const Tunique& u : _rules->uniques) groups.push_back(u.names());
            for (std::size_t i = 0; i < _lines.size(); i++) for (const Trule& rule : _rules->checks) {
                Tx tx;
                if (made(rule, _lines[i].item, tx)) conditions[i].push_back({ &rule, std::move(tx) });
            }
        }
        complete(conditions, groups);
        for (std::size_t i = 0; i < _lines.size(); i++) for (const Condition& c : conditions[i]) {
            Line& line = _lines[i];
            const std::vector<const Tattr*> own = mine(line, c.tx);
            if (!own.empty() && std::none_of(own.begin(), own.end(), [&](const Tattr* a) { return writes(line, *a); })) continue;       // rien de ce que juge la règle ne change
            const std::string why = broken(*c.rule, c.tx, line);
            if (!why.empty()) line.broken.push_back(_model + " : règle " + why);
        }
        for (const Tattr* a : _content.unique) unique({ a->name });
        for (const Names& names : groups) {
            _tms.db()->index(_tms.name(), names);
            unique(names);
        }
        return sorted(fromServer);
    }

private:
    TmsGb::Items sorted(bool fromServer) const {
        std::vector<std::string> refused, broken, all;
        for (const Line& line : _lines) {
            refused.insert(refused.end(), line.refused.begin(), line.refused.end());
            broken.insert(broken.end(), line.broken.begin(), line.broken.end());
            all.insert(all.end(), line.refused.begin(), line.refused.end());
            all.insert(all.end(), line.broken.begin(), line.broken.end());
        }
        if (all.empty()) return _items;
        if (!fromServer) throw TdbRefused(all);
        if (!broken.empty()) Log::tm("reçu du serveur et gardé, malgré une règle : " + std::string(TdbRefused(broken).what()));
        if (!refused.empty()) Log::tm("reçu du serveur, ligne laissée : " + std::string(TdbRefused(refused).what()));
        TmsGb::Items good;
        for (const Line& line : _lines) if (line.refused.empty()) good.push_back(line.item);
        return good;
    }

    // ---------------------------------------------------------------- ce que dit un objet

    /** Faux si l'objet ne dit rien de cette colonne : l'enregistrement la laisse comme elle est. */
    bool writes(const Line& line, const Tattr& a) const {
        const BaseField& f = a.of(*line.item);
        return line.key == 0 || !absent(f.getValue()) || f.cleared();
    }

    /** Ce que contiendra la colonne. */
    Tany value(const Line& line, const Tattr& a) const {
        const Tany& v = a.of(*line.item).getValue();
        if (!absent(v)) return v;
        const std::map<std::string, Tany>& from = writes(line, a) ? _table->absents : line.row;
        const auto it = from.find(a.name);
        return it == from.end() ? Tany() : it->second;
    }

    /** La même, en clair : c'est elle qu'une règle juge. */
    Tany clear(const Line& line, const BaseField& f) const {
        if (f.isSecure()) return f.clearValue();
        const Tattr* a = own(line, f);
        return a ? value(line, *a) : f.getValue();          // sans elle : le champ d'un autre objet, atteint par un lien
    }

    /** Ce champ, si c'est l'un des siens. */
    const Tattr* own(const Line& line, const BaseField& f) const {
        return _class.at(reinterpret_cast<const char*>(&f) - reinterpret_cast<const char*>(static_cast<const TobGb*>(line.item)));
    }

    std::vector<const Tattr*> mine(const Line& line, const Tx& tx) const {
        std::vector<const Tattr*> r;
        for (const BaseField* f : tx.fields()) if (const Tattr* a = own(line, *f)) r.push_back(a);
        return r;
    }

    /** `code = "DLA"` ; la valeur d'un champ chiffré n'est jamais montrée. */
    std::string said(const Line& line, const Tattr& a) const {
        return a.of(*line.item).isSecure() ? a.name : a.name + " = " + spokenCell(value(line, a));
    }

    // ---------------------------------------------------------------- règles

    /** Une règle qui plante (un lien vide qu'elle suit…) ne juge rien : l'enregistrement continue, et c'est noté. */
    bool made(const Trule& rule, void* on, Tx& tx) const {
        try { tx = rule.make(on); return true; }
        catch (const std::exception& e) {
            Log::tm(_model + " : règle " + rule.name + " non vérifiée (" + e.what() + ")");
            return false;
        }
    }

    /** La règle telle qu'on la lit, si elle est violée ; sinon rien. */
    std::string broken(const Trule& rule, const Tx& tx, const Line& line) const {
        const std::optional<bool> kept = tx.test([&](const BaseField& f, const std::string&) { return clear(line, f); });
        if (!kept || *kept) return "";
        return rule.name.empty() ? tx.readable() : rule.name + " (" + tx.readable() + ")";
    }

    // ---------------------------------------------------------------- ce que l'objet ne dit pas

    /** Une modification partielle : les colonnes que l'objet ne donne pas, et dont dépend une règle à plusieurs champs, sont lues dans la base. */
    void complete(const std::vector<std::vector<Condition>>& conditions, const std::vector<Names>& groups) {
        Names wanted;
        std::vector<Line*> partial;
        for (std::size_t i = 0; i < _lines.size(); i++) {
            Line& line = _lines[i];
            if (line.key == 0) continue;
            bool misses = false;
            const auto look = [&](const std::vector<const Tattr*>& together) {
                if (std::none_of(together.begin(), together.end(), [&](const Tattr* a) { return writes(line, *a); })) return;
                for (const Tattr* a : together) if (!writes(line, *a)) {
                    misses = true;
                    if (std::find(wanted.begin(), wanted.end(), a->name) == wanted.end()) wanted.push_back(a->name);
                }
            };
            for (const Condition& c : conditions[i]) look(mine(line, c.tx));
            for (const Names& names : groups) look(attrs(names));
            if (misses) partial.push_back(&line);
        }
        if (partial.empty()) return;
        Names columns = { "_id" };
        columns.insert(columns.end(), wanted.begin(), wanted.end());
        std::map<std::int64_t, std::vector<Line*>> byKey;
        for (Line* line : partial) byKey[line->key].push_back(line);
        for (std::size_t i = 0; i < partial.size(); i += TdataRows::PACK) {
            Values keys;
            for (std::size_t j = i; j < std::min(partial.size(), i + TdataRows::PACK); j++) keys.push_back(Tany(partial[j]->key));
            for (Values& row : _tms.db()->rows(_tms.name(), columns, Tx(&field("_id"), Top::In, std::move(keys))))
                for (Line* line : byKey[std::get<std::int64_t>(row[0])]) for (std::size_t c = 1; c < columns.size(); c++) line->row[columns[c]] = row[c];
        }
    }

    // ---------------------------------------------------------------- valeurs uniques

    /** Les valeurs de ces colonnes, prises ensemble, ne servent qu'une fois. Une valeur absente n'est jamais en double, comme en SQL. */
    void unique(const Names& names) {
        const std::vector<const Tattr*> columns = attrs(names);
        std::unordered_set<std::int64_t> leaving;               // ces lignes changent de valeur dans le même enregistrement
        std::vector<std::pair<Line*, Values>> asked;
        for (Line& line : _lines) {
            if (!line.refused.empty() || std::none_of(columns.begin(), columns.end(), [&](const Tattr* a) { return writes(line, *a); })) continue;
            if (line.key != 0) leaving.insert(line.key);
            Values found;
            for (const Tattr* a : columns) {
                Tany v = plain(stored(a->model().getType(), value(line, *a)));
                if (absent(v)) break;
                found.push_back(std::move(v));
            }
            if (found.size() == columns.size()) asked.emplace_back(&line, std::move(found));
        }
        if (asked.empty()) return;
        std::map<Values, std::int64_t> owners;                  // à qui sont ces valeurs dans la base
        Names read = { "_id" };
        read.insert(read.end(), names.begin(), names.end());
        for (std::size_t i = 0; i < asked.size(); i += TdataRows::PACK) {
            Tx where;
            for (std::size_t c = 0; c < columns.size(); c++) {
                std::set<Tany> values;
                for (std::size_t j = i; j < std::min(asked.size(), i + TdataRows::PACK); j++) values.insert(asked[j].second[c]);
                where = std::move(where) && Tx(&columns[c]->model(), Top::In, Values(values.begin(), values.end()));
            }
            for (const Values& row : _tms.db()->rows(_tms.name(), read, where)) {
                Values found;
                for (std::size_t c = 0; c < columns.size(); c++) {
                    Tany v = plain(stored(columns[c]->model().getType(), row[c + 1]));
                    if (!absent(v)) found.push_back(std::move(v));
                }
                if (found.size() == columns.size()) owners[std::move(found)] = std::get<std::int64_t>(row[0]);
            }
        }
        std::map<Values, const Line*> first;
        for (const auto& [line, found] : asked) {
            const auto owner = owners.find(found);
            const Line* same = first.emplace(found, line).first->second;
            const bool twice = same->item != line->item && (line->key == 0 || line->key != same->key);
            const bool taken = owner != owners.end() && owner->second != line->key && leaving.count(owner->second) == 0;
            if (!twice && !taken) continue;
            if (columns.size() == 1) { line->refused.push_back(_model + "." + said(*line, *columns[0]) + " : déjà pris"); continue; }
            std::string text;
            for (const Tattr* a : columns) text += (text.empty() ? "" : ", ") + said(*line, *a);
            line->refused.push_back(_model + " (" + text + ") : déjà pris");
        }
    }

    std::vector<const Tattr*> attrs(const Names& names) const {
        std::vector<const Tattr*> r;
        for (const std::string& name : names) if (const Tattr* a = _class.getAttr(name)) r.push_back(a);
        return r;
    }

    const BaseField& field(const std::string& name) const { return _class.getAttr(name)->model(); }

    const TmsGb& _tms;
    const Tclass& _class;
    const std::string _model;
    const TmsGb::Items& _items;
    const Tcontent& _content;
    const std::shared_ptr<const TmsRules::All> _rules;
    const std::shared_ptr<Ttable> _table;
    std::vector<Line> _lines;
};

} // namespace

TmsGb::Items TdataChecker::check(const TmsGb& tms, const TmsGb::Items& items, bool fromServer) {
    const std::shared_ptr<const Tcontent> content = tms.core().shape().content;
    if (content->free() && tms.core().rules.empty()) return items;
    return Checker(tms, items, *content, tms.core().rules.empty() ? nullptr : tms.core().rules.all()).run(fromServer);
}

} // namespace ai::tambo::tmodeler
