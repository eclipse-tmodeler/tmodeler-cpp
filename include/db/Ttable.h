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

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "TModelObserver.h"
#include "TtableDriver.h"
#include "TtableLink.h"

namespace ai::tambo::tmodeler {

class BaseField;
class Tattr;
class Tclass;

/** Ce que contient un modèle (médias, liens, listes, JSON) et les règles de ses champs, noté une fois pour tous ses objets. */
struct Tcontent {
    bool media = false, model = false, list = false, dict = false, link = false;
    std::vector<const Tattr*> required;             // notNull(), sans valeur par défaut
    std::vector<const Tattr*> ruled;                // check(…)
    std::vector<const Tattr*> unique;               // unique()
    /** Aucune règle sur ses champs. */
    bool free() const { return required.empty() && ruled.empty() && unique.empty(); }
};

/** Une table décrite, ses règles, et ceux qui veulent savoir quand elle change. */
class Ttable {
public:
    explicit Ttable(TtableDriver driver);
    const TtableDriver& driver() const { return _driver; }
    const std::string& name() const { return _driver.getName(); }

    /** Ce qui est écrit quand un objet ne donne pas la valeur : la valeur par défaut du modèle (voir aussi [Tdb::createTable]). */
    std::map<std::string, Tany> absents;
    std::shared_ptr<const Tcontent> content;
    /** Le modèle rangé ici : c'est lui qui dit dans quelle base va sa table. */
    const Tclass* model = nullptr;
    /** Colonnes cherchées ensemble (`unique(e.name && e.city)`) : un index pour chaque groupe. */
    std::vector<std::vector<std::string>> groups;

    /** Garde les abonnés de la table qu'elle remplace : vider une table ou changer de base ne coupe ni `onChange` ni la synchronisation. */
    void adopt(const Ttable* old);
    /** La même table pour une autre base : ce qui a été noté sur l'ancienne base (valeurs absentes) n'est pas repris. */
    std::shared_ptr<Ttable> copy() const;
    /** Les liens de cette table qui demandent quelque chose quand l'objet cité est supprimé (`onDelete`). */
    std::vector<TtableLink> links() const;
    /** L'index d'un groupe de colonnes. */
    std::string groupScript(const std::vector<std::string>& columns) const;

    void addObserver(const std::shared_ptr<TModelObserver>& observer);
    void removeObserver(const std::shared_ptr<TModelObserver>& observer);
    void notifyChange(const KeysType& keys, bool onCreate, bool onUpdate, bool onDelete);
    void notifyEmit(TBaseModel& item);
    void notifyServer(const KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config,
        bool onServeCreate, bool onServeUpdate, bool onServeDelete, bool onServeRefresh);

private:
    std::vector<std::shared_ptr<TModelObserver>> observers() const;

    TtableDriver _driver;
    /** Partagés avec la table qui la remplace : un abonné arrivé sur l'une est connu de l'autre. */
    struct Watchers { std::mutex lock; std::vector<std::shared_ptr<TModelObserver>> all; };
    std::shared_ptr<Watchers> _watchers;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::Ttable;
}
