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
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../db/TModelObserver.h"
#include "../db/TtableField.h"
#include "../model/TBaseModel.h"
#include "data/TmsCore.h"
#include "filter/JoinType.h"
#include "filter/Tquery.h"
#include "observer/TModelCallback.h"
#include "result/TqResult.h"

namespace ai::tambo::tmodeler {

class Tdb;
class TdataStates;
class TdbRefused;
class TFeatureGb;
class TFlowGb;
class TServerConfigBase;

/**
 * Le gestionnaire d'un modèle, sans son type : tout ce que `Tms<Product>` sait faire et qui ne dépend pas de `Product`.
 * Léger, il se copie : les règles et les abonnés sont notés une fois pour la classe (`TmsCore`), une requête est partagée
 * par toute sa chaîne d'appels (`Tquery`).
 */
class TmsGb {
public:
    using CoreOf = TmsCore& (*)();
    using Items = std::vector<TBaseModel*>;
    /** Appelé pour chaque ligne lue : dit où ranger ses objets, un par modèle de la requête. */
    using Fresh = std::function<void(TBaseModel** parts)>;

    // ------------------------------------------------------------ qui il est
    Tclass* modelClass(std::size_t i = 0) const { return &core(i).klass(); }
    std::size_t models() const { return _count; }
    TmsCore& core(std::size_t i = 0) const { return _cores[i](); }
    /** Le nom de sa table : `models_shops_Product`. */
    const std::string& name() const { return core().table(); }
    std::string toString() const { return modelClass()->name() + ".tms"; }
    /** Du même modèle. */
    bool operator==(const TmsGb& o) const { return modelClass()->equals(*o.modelClass()); }
    bool operator!=(const TmsGb& o) const { return !(*this == o); }

    // ------------------------------------------------------------ sa table
    /** La base où vit ce modèle, cherchée à chaque fois ; lève `std::runtime_error` s'il n'y en a aucune. */
    std::shared_ptr<Tdb> db() const;
    std::string dbId() const { ready(); return modelClass()->getDb(); }
    /** Prépare la table au besoin ; faux si la base ne la veut pas, ou s'il n'y a pas encore de base. */
    bool ready() const;
    bool exists() const;
    int size() const;
    bool isEmpty() const { return !isNotEmpty(); }
    bool isNotEmpty() const;
    /** Demander les champs d'un modèle prépare sa table, comme en 1.0.0. */
    std::vector<std::string> fieldsKeys() const { ready(); return modelClass()->fieldsKeys(); }
    std::vector<std::vector<std::string>> allFieldsKeys() const;
    std::vector<std::string> geoFieldsKeys() const { ready(); return modelClass()->geoFieldsKeys(); }
    std::vector<TtableField> tableFields() const;
    std::vector<std::vector<TtableField>> tableAllFields() const;
    /** Vide la table et la recrée ; ses abonnés restent. */
    bool clear() const;
    /** Le prochain id libre : le plus grand, plus un. */
    std::int64_t avid() const;
    /** Une requête écrite à la main, pour les outils. */
    TqResult query(const std::string& sql) const;

    // ------------------------------------------------------------ ses abonnés
    void addObserver(const std::shared_ptr<TModelObserver>& observer) const;
    void removeObserver(const std::shared_ptr<TModelObserver>& observer) const;
    void onModelChange(ModelCallback c) const { callbacks()->addOnChangeCallback(std::move(c)); }
    void onChange(ModelCallback c) const { callbacks()->addOnChangeCallback(std::move(c)); }
    void onSave(ModelCallback c) const { callbacks()->addOnSaveCallback(std::move(c)); }
    void onCreate(ModelCallback c) const { callbacks()->addOnCreateCallback(std::move(c)); }
    void onUpdate(ModelCallback c) const { callbacks()->addOnUpdateCallback(std::move(c)); }
    void onDelete(ModelCallback c) const { callbacks()->addOnDeleteCallback(std::move(c)); }
    void onServeCreate(ServerCallback c) const { callbacks()->addOnServeCreateCallback(std::move(c)); }
    void onServeUpdate(ServerCallback c) const { callbacks()->addOnServeUpdateCallback(std::move(c)); }
    void onServeDelete(ServerCallback c) const { callbacks()->addOnServeDeleteCallback(std::move(c)); }
    void onServeRefresh(ServerCallback c) const { callbacks()->addOnServeRefreshCallback(std::move(c)); }

    // ------------------------------------------------------------ une requête, sans le type de ses objets
    const std::shared_ptr<Tquery>& asked() const { return _query; }
    /** Celle de ce gestionnaire, ou une nouvelle s'il n'en a pas. */
    std::shared_ptr<Tquery> open() const;
    /** Une nouvelle, avec ces variables ; elle garde le réglage de celle d'avant (`lazy`, `join`…). */
    std::shared_ptr<Tquery> open(Items items) const;
    /** Comme [open], avec des variables créées par TModeler si elle n'en a pas. */
    std::shared_ptr<Tquery> openOwned() const;
    /** Ajoute une condition. Le lien entre deux variables (`o.customer == c`) y met la table de la seconde. */
    void where(Tquery& q, const Tx& tx) const;
    /** Met la table de la seconde variable dans la requête, avec toute la condition [tx]. */
    void merging(Tquery& q, const Tx& tx) const;
    void sort(Tquery& q, const std::vector<Tx>& all) const;
    void group(Tquery& q, const std::vector<const BaseField*>& fields) const;
    /** Lit les lignes de la requête ; rend faux si la base ne l'a pas comprise. */
    bool read(Tquery& q, const Fresh& fresh) const;
    /** Le texte envoyé au serveur ; vide s'il n'y a pas de requête. */
    std::string build4server() const;

    /** L'objet qui a cette clé locale, ou cet id ; `nullptr` s'il n'est pas dans la base. */
    std::shared_ptr<TBaseModel> oneByKey(std::int64_t key) const;
    std::shared_ptr<TBaseModel> oneById(std::int64_t id) const;
    std::vector<std::shared_ptr<TBaseModel>> manyByKeys(const KeysType& keys) const;
    std::vector<std::shared_ptr<TBaseModel>> manyByIds(const KeysType& ids) const;
    /** Remplit [item] avec la ligne qui a cette clé (`_id`), ou cet [id]. */
    bool fill(TBaseModel& item, std::int64_t key, bool byId = false) const;
    /** Remplit [item] avec le premier objet enregistré ([start]) ou le dernier, après en avoir passé [skip]. */
    bool edge(TBaseModel& item, bool start, int skip) const;

    // ------------------------------------------------------------ enregistrer et supprimer, sans le type des objets
    /** Crée ou modifie, avec l'état et les liens ; [checked] : les règles sont vérifiées. Rend le nombre d'objets écrits. */
    int keep(bool fromServer, const Items& items, const ServedItems& onServed = nullptr, bool checked = true) const;
    /** Les lignes seulement : ni état, ni liens. */
    int createRows(const Items& items) const;
    int updateRows(const Items& items) const;
    int remove(bool fromServer, const Items& items) const;
    /** Donne des clés à ces objets, comme s'ils étaient enregistrés après tous les autres, sans rien écrire. */
    int simulate(const Items& items) const;
    /** Prévient les abonnés de l'application que ces objets ont changé, sans rien écrire. */
    int publish(const Items& items) const;

    // ------------------------------------------------------------ avec le serveur
    /** L'adresse de ce modèle sur le serveur, et son nom là-bas ; celle de sa base. */
    std::shared_ptr<TServerConfigBase> serverConfig() const;
    std::string serverName() const;
    std::shared_ptr<TServerConfigBase> baseServerConfig() const;
    /** La même demande : la réponse remplira ce flux, pour cette fonctionnalité. */
    TmsGb asking(std::shared_ptr<TFlowGb> flow, std::shared_ptr<TFeatureGb> feature = nullptr) const;
    /** Envoie ces objets : ceux qu'il n'a pas encore, et ceux qui ont changé. [result] reçoit ce qu'il a rendu. */
    void serve(const Items& items, const ServedItems& result = nullptr) const;
    void serveCreate(const KeysType& keys, const ServedItems& result = nullptr) const;
    void serveUpdate(const KeysType& keys, const ServedItems& result = nullptr) const;
    void serveDelete(const KeysType& keys, const ServedItems& result = nullptr) const;
    void serveRefresh(const KeysType& keys = {}, std::shared_ptr<RequestConfigBase> config = nullptr, const ServedItems& result = nullptr) const;
    void serveCreateByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config = nullptr, const ResultCallback& res = nullptr) const;
    void serveUpdateByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config = nullptr, const ResultCallback& res = nullptr) const;
    void serveDeleteByIds(const KeysType& keys = {}, const std::shared_ptr<RequestConfigBase>& config = nullptr, const ResultCallback& res = nullptr) const;
    void serveRefreshByIds(const KeysType& keys = {}, const std::shared_ptr<RequestConfigBase>& config = nullptr, const ResultCallback& res = nullptr) const;

protected:
    TmsGb(const CoreOf* cores, std::size_t count, std::shared_ptr<Tquery> query = nullptr) : _cores(cores), _count(count), _query(std::move(query)) {}

    void check(std::string name, std::function<Tx(void*)> rule) const { core().rules.check({ std::move(name), std::move(rule) }); }
    void unique(std::function<std::vector<std::string>()> names) const { core().rules.unique({ std::move(names) }); }

    const CoreOf* _cores;
    std::size_t _count;
    std::shared_ptr<Tquery> _query;

private:
    std::shared_ptr<TModelCallback> callbacks() const;
    /** Met dans la requête les tables des variables citées, puis le reste de la condition ; [whole] : tout va avec la table ajoutée. */
    void arrange(Tquery& q, const Tx& tx, bool whole) const;
    void plain(Tquery& q, const Tx& tx) const;
    /** Ce que devient un champ qui n'est à aucune variable de cette requête. */
    Tquery::Stray stray(const Tquery& q) const;
    void many(const KeysType& keys, bool byId, const Fresh& fresh) const;

    /** Des objets à remettre comme avant si l'écriture est annulée ; [nested] : ils peuvent alors ne plus exister. */
    using Later = std::function<void(const std::function<void(TBaseModel&)>&)>;
    static Later later(const Items& items, bool nested);
    static void undoable(const Items& items, bool nested);
    TdbRefused refused(const std::string& what) const;
    struct Sending { KeysType creates, updates; };
    static void sort(const TBaseModel& item, Sending& all);
    int store(bool fromServer, const Items& items, bool manual, bool checked, Sending& sending) const;
    int saveX(const Items& items, TdataStates& states) const;
    int alone(const Items& items, bool create) const;
    void send(const Sending& all, const ServedItems& result) const;
    std::shared_ptr<RequestConfigBase> attached(bool always) const;
    ResultCallback answered(const ServedItems& result, bool flow) const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms {
    using ::ai::tambo::tmodeler::TmsGb;
}
