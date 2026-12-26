/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TdataLinks.h"
#include <algorithm>
#include <map>
#include <unordered_set>
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "model/TModelGb.h"
#include "model/Tlinker.h"
#include "ms/data/TdataRows.h"

namespace ai::tambo::tmodeler {

namespace {

using Key = std::pair<const Tclass*, std::int64_t>;

/** Seul un modèle synchronisable note ceux qui le citent. */
bool notes(const Tclass& c) { return c.getAttr("linkers") != nullptr; }

} // namespace

std::vector<TdataLinks::Cited> TdataLinks::cited(const TmsGb::Items& owners) {
    std::vector<Cited> all;
    if (owners.empty()) return all;
    const Tclass& c = owners.front()->clazz();
    std::map<Key, std::size_t> places;
    const auto refuse = [&](const std::string& field) { return TdbRefused(c.name() + "." + field + " : l'objet cité n'est pas enregistré"); };
    const auto add = [&](const std::shared_ptr<TBaseModel>& v, const TBaseModel* owner, const std::string& field) {
        const Tclass& its = v->clazz();
        if (!notes(its)) return;
        const auto [it, fresh] = places.emplace(Key(&its, v->isSaved() ? -v->_id.get() : v->id.get()), all.size());
        if (fresh) all.emplace_back();
        Cited& target = all[it->second];
        // Une copie que seul ce lien connaît ne sert qu'une fois : 900 livres du même auteur en portent 900.
        if (target.copies.empty() || v.use_count() > 2) target.copies.push_back(v);
        if (target.links.empty() || target.links.back().owner != owner || target.links.back().field != &field) target.links.push_back({ owner, &field });      // deux fois dans la même liste : noté une fois
    };
    for (TBaseModel* owner : owners) {
        // Un lien lu dans la base et inchangé y est déjà noté. Une clé locale donnée sans son objet : il faut le lire pour l'y noter.
        for (const Tattr* a : c.links()) {
            ModelFieldGb& link = static_cast<ModelFieldGb&>(a->of(*owner));
            if (!link.take()) throw refuse(a->name);
            if (link.isLoaded()) continue;
            std::shared_ptr<TBaseModel> target = link.held();
            if (!target && link.dep() < 0) target = link.item();
            if (target) add(target, owner, a->name);
        }
        for (const Tattr* a : c.lists()) {
            ListFieldGb& list = static_cast<ListFieldGb&>(a->of(*owner));
            if (a->name == "linkers") continue;
            if (!list.take()) throw refuse(a->name);
            if (list.origin() == ListFieldGb::Origin::LOADED) continue;
            const bool read = list.origin() == ListFieldGb::Origin::GIVEN && list.unread() && list.min().value_or(0) < 0;
            for (const auto& target : read ? list.items() : list.held()) add(target, owner, a->name);
        }
    }
    return all;
}

void TdataLinks::note(const std::vector<Cited>& all, const TmsGb::Items& updated) {
    if (all.empty()) return;
    // Rien ne peut être déjà noté pour un objet neuf. Pour les autres : la clé du lien noté, par propriétaire et par champ.
    std::map<std::pair<std::int64_t, std::string>, KeysType> noted;
    const TmsGb& tms = Tlinker::tms;
    if (!updated.empty()) {
        const std::string model = updated.front()->getModelName();
        KeysType owners;
        for (const TBaseModel* v : updated) owners.push_back(v->_id.get());
        for (std::size_t i = 0; i < owners.size(); i += TdataRows::PACK)
            tms.db()->executeQuery("SELECT _id, field, fk FROM " + tms.name() + " WHERE fk IN (" + TdataRows::list(owners, i) + ") AND model = ?", { Tany(model) }, [&](const Trow& row) {
                const Tany key = row.cell(0), field = row.cell(1), fk = row.cell(2);
                noted[{ std::get<std::int64_t>(fk), cellText(field) }].push_back(std::get<std::int64_t>(key));
            });
    }
    const auto missing = [&](const std::vector<Link>& links, const ListFieldGb& linkers) {
        std::unordered_set<std::int64_t> here;              // lue seulement si l'un d'eux a déjà été noté : un objet souvent cité en porte des milliers
        bool read = false;
        const auto has = [&](std::int64_t key) {
            if (!read) { const KeysType keys = linkers.ids(); here.insert(keys.begin(), keys.end()); read = true; }
            return here.count(-key) > 0;
        };
        std::vector<Link> r;
        for (const Link& l : links) {
            const auto it = noted.find({ l.owner->_id.get(), *l.field });
            if (it == noted.end() || std::none_of(it->second.begin(), it->second.end(), has)) r.push_back(l);
        }
        return r;
    };
    for (const Cited& target : all) {
        TModelGb& item = static_cast<TModelGb&>(*target.copies.front());
        if (missing(target.links, item.linkers).empty()) continue;
        const TmsGb& home = item.manager();
        if (!home.ready()) continue;
        // C'est la base qui sait : une autre copie de cet objet a pu être citée depuis, et celle-ci peut n'avoir que son id du serveur.
        std::int64_t key = 0;
        ListField<Tlinker> known;
        const auto read = [&] {
            const bool saved = item.isSaved();
            home.db()->executeQuery("SELECT _id, linkers FROM " + home.name() + (saved ? " WHERE _id = ?" : " WHERE id = ?"), { Tany(saved ? item._id.get() : item.id.get()) }, [&](const Trow& row) {
                key = std::get<std::int64_t>(row.cell(0));
                known.loaded(row.cell(1));
            });
        };
        read();
        if (key == 0 && !item.isSaved()) {                  // connu du serveur, pas encore de cet appareil
            home.keep(false, { &item }, nullptr, false);
            read();
        }
        if (key == 0) continue;
        std::vector<Tlinker> fresh;
        for (const Link& l : missing(target.links, known)) {
            Tlinker one;
            one.model = l.owner->getModelName();
            one.field = *l.field;
            one.fk = l.owner->_id.get();
            fresh.push_back(std::move(one));
        }
        if (fresh.empty()) continue;
        TmsGb::Items items;
        for (Tlinker& one : fresh) items.push_back(&one);
        tms.keep(false, items);
        std::string text = cellText(known.getValue());
        text.pop_back();                                    // le « ] » de la fin
        for (const Tlinker& one : fresh) {
            noted[{ one.fk.get(), one.field.get() }].push_back(one._id.get());
            text += (text.size() == 1 ? "" : ",") + std::to_string(-one._id.get());
        }
        text += "]";
        if (!home.db()->executeUpdate(home.name(), { { "linkers" } }, { Tany(text) }, "_id", Tany(key)))
            throw TdbRefused(home.modelClass()->name() + " : lien impossible à noter (" + home.db()->lastError() + ")");
        home.db()->notifyChange(home.name(), { key }, false, true, false);
        for (const auto& copy : target.copies) {
            BaseField& linkers = static_cast<TModelGb&>(*copy).linkers;
            TdbAtomic::undo([copy, before = linkers.getValue()] { static_cast<TModelGb&>(*copy).linkers.loaded(before); });
            linkers.loaded(Tany(text));
        }
        if (item.saveX(false) == ProcessType::SERVE) {
            const TmsGb manager = home;
            TdbAtomic::after([manager, key] { manager.serveUpdate({ key }); });
        }
    }
}

} // namespace ai::tambo::tmodeler
