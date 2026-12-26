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
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../core/TmSchema.h"
#include "../field/advanced/JsonField.h"
#include "../field/advanced/ListFieldGb.h"
#include "../field/advanced/ModelFieldGb.h"
#include "../field/common/IntField.h"
#include "../ms/server/ProcessType.h"

namespace ai::tambo::tmodeler {

class TFile;
class TmsGb;
class TServerConfigBase;
template <class... Ts>
class Tlist;

/** Les objets que rend un envoi au serveur ; `nullptr` si l'envoi a échoué. */
using ServedItems = std::function<void(const std::vector<std::shared_ptr<TBaseModel>>* items)>;

/** Tout objet rangé dans une base : ses clés, et ce qu'on peut lui demander sans connaître son type. */
class TBaseModel : public Tob {
    TM_SCHEMA_BASE(TMSuper(Tob), TBaseModel, "", TF(_id), TF(id), TF(meta))

    /** La clé locale, donnée par la base de l'appareil. */
    IntField _id = IntField().primaryKey().autoIncrement().notNull().unique();
    /** L'id donné par le serveur ; absent tant que l'objet n'y est pas. */
    IntField id = IntField().unique();
    /** Des données libres. */
    JsonField meta;

    TBaseModel() = default;
    TBaseModel(const TBaseModel& o) : Tob(o), _id(o._id), id(o.id), meta(o.meta), _null(o._null) {}
    TBaseModel(TBaseModel&& o) noexcept;
    TBaseModel& operator=(const TBaseModel& o);
    TBaseModel& operator=(TBaseModel&& o) noexcept;
    ~TBaseModel() override = default;

    // ------------------------------------------------------------ qui il est
    /** Le nom de sa table : `models_shops_Product`. */
    const std::string& getModelName() const { return clazz().modelName(); }
    std::int64_t lid() const { return _id.get(); }
    virtual const IntField& key() const { return _id; }
    virtual IntField& key() { return _id; }
    virtual std::string keyName() const { return "_id"; }
    /** Le champ qui le désigne le mieux : `id` s'il est au serveur, `_id` sinon. */
    const IntField& ids() const { return isServed() ? id : _id; }
    /** La clé signée : l'id du serveur, ou la clé locale en négatif ; 0 s'il n'a jamais été enregistré. */
    std::int64_t sKey() const { return isServed() ? id.get() : -_id.get(); }
    /** Le gestionnaire de son modèle : `Product::tms`. */
    TmsGb& manager() const;

    // ------------------------------------------------------------ dans la base
    /** Crée la ligne, ou modifie celle qui est là. Rend le nombre d'objets écrits : 0, c'est refusé. */
    virtual int save();
    /** [fromServer] : la valeur vient du serveur ; elle n'y repart pas. */
    virtual int save(bool fromServer);
    virtual int create();
    virtual int update();
    /** Supprime l'objet. S'il est au serveur, il est marqué supprimé, et disparaît quand le serveur l'a confirmé. */
    virtual int del();
    virtual int del(bool fromServer);
    /** Oublie sa clé : le prochain enregistrement crée un autre objet. */
    virtual void reset() { key().set(nullptr); key().cleared(false); }
    void clone() { reset(); }
    /** Le range parmi les objets arrêtés. */
    virtual void stop() {}

    virtual bool isCreated() const { return !key().empty(); }
    bool isSaved() const { return _id.exists(); }
    bool isServed() const { return id.exists(); }
    /** Enregistré ici, pas encore au serveur. */
    bool onCreate() const { return id.empty() && _id.exists(); }
    /** Changé ici depuis son dernier envoi au serveur. */
    virtual bool onUpdate() const { return false; }
    /** Supprimé ici, pas encore au serveur. */
    virtual bool onDelete() const { return false; }
    virtual bool onActionDelete() const { return false; }
    virtual bool onStopped() const { return false; }
    /** Il a une clé, et n'est ni supprimé ni arrêté. */
    virtual bool exists() const { return !empty() && !onActionDelete() && !onStopped(); }
    virtual bool empty() const { return key().empty(); }
    /** Ce que rend une recherche qui n'a rien trouvé : un objet vide, marqué ainsi. */
    virtual bool isNull() const { return _null; }
    virtual void null(bool v) { _null = v; }
    void setNull(bool v) { null(v); }
    /** `true` : l'enregistrer de lui-même quand un autre le cite (`command.client = cli`). */
    virtual bool saveOnLinking() { return false; }

    /** Même table, et même clé locale ou même id. */
    bool operator==(const TBaseModel& o) const;
    bool operator!=(const TBaseModel& o) const { return !(*this == o); }
    bool operator==(std::int64_t k) const { return !key().empty() && key().get() == k; }
    bool operator!=(std::int64_t k) const { return !(*this == k); }
    /** Du même modèle. */
    bool family(const TBaseModel& o) const { return clazz() == o.clazz(); }

    // ------------------------------------------------------------ ce que TModeler lui demande
    /** Avant d'écrire l'objet : son état local est créé. */
    virtual void init() { initStates(); }
    /** `TextField name = init<TextField>().len(120);` : la même chose que `TextField().len(120)`. */
    template <class F>
    static F init() { return F(); }
    virtual void initStates() {}
    /** Après l'avoir écrit, avant de le supprimer : note la date, et dit ce qu'il reste à faire. */
    virtual ProcessType saveX(bool /*fromServer*/, bool /*manualServe*/ = false) { return ProcessType::NONE; }
    virtual ProcessType deleteX(bool /*fromServer*/, bool /*manualServe*/ = false) { return ProcessType::NONE; }
    /** Le serveur l'a reçu. */
    virtual void applyUpload() {}
    /** Tout enregistrement part aussi au serveur. */
    virtual bool autoServe() const { return false; }
    /** L'adresse de ce modèle sur le serveur : à écrire dans la classe quand il se synchronise. */
    virtual std::shared_ptr<TServerConfigBase> onSync() const;

    // ------------------------------------------------------------ ses champs
    const Tattr* attr(const std::string& name) const { return clazz().getAttr(name); }
    /** Le champ de ce nom ; `nullptr` s'il n'existe pas. */
    BaseField* field(const std::string& name);
    const BaseField* field(const std::string& name) const { return const_cast<TBaseModel*>(this)->field(name); }
    std::vector<ModelFieldGb*> modelFields();
    std::vector<ListFieldGb*> listFields();
    std::vector<ModelFieldGb*> getModelFields() { return modelFields(); }
    std::vector<ListFieldGb*> getListFields() { return listFields(); }

    // ------------------------------------------------------------ ses liens
    /** Lit tout de suite les objets qu'il cite. */
    void resolveDeepLink() override;
    /** Les suit sur [depth] niveaux au plus (1 = les liens directs), quelle que soit la limite de l'application. */
    void resolveDeepLink(int depth);
    /** Oublie les liens vers des objets qui ne sont pas au serveur ; [contentLink] : son modèle a des liens. */
    void clearLocalLinks(bool contentLink = true);
    /** Le même, sauf vers les modèles [excludes]. */
    void clearLocalLinks(const std::vector<const TmsGb*>& excludes, bool contentLink = true);
    /** Reprend les listes de [it] là où les siennes sont vides. */
    void notifyDicts(const TBaseModel& it, bool contentDict = true);
    /** Les objets de cette classe qu'on atteint en suivant ses liens ; [changed] : seulement ceux que le serveur n'a pas encore. */
    std::vector<std::shared_ptr<TBaseModel>> collect(const Tclass& c, int depth = 3, bool changed = false) const;
    /** Ceux qu'il cite lui-même. */
    std::vector<std::shared_ptr<TBaseModel>> cited(const Tclass& c) const;

    /** Ceux de ce modèle qu'il cite lui-même : `order.findItemsOf(Product::tms)`. */
    template <class M>
    auto findItemsOf(const M& model) const { return typed<typename M::T>(cited(*model.modelClass())); }
    /** Les mêmes, en suivant aussi les liens de ceux qu'il cite. */
    template <class M>
    auto findItemsDeep(const M& model, int depth = 3) const { return typed<typename M::T>(collect(*model.modelClass(), depth)); }
    /** Seulement ceux qui ont changé ici depuis leur dernier envoi au serveur. */
    template <class M>
    auto findOnUpdateItemsDeep(const M& model, int depth = 3) const { return typed<typename M::T>(collect(*model.modelClass(), depth, true)); }

    // ------------------------------------------------------------ ses fichiers
    /** Ceux qui sont sur l'appareil, par `<clé>.<champ>`. */
    std::map<std::string, TFile> getMedias() const;
    /** Fait précéder chaque fichier de l'adresse du serveur. */
    void notifyMedias(const std::string& host, const std::string& mediaHost);
    std::vector<std::string> getMediaFields(bool contentMedia = true) const;
    void clearMedias(bool contentMedia = true);

private:
    template <class T>
    static Tlist<T> typed(const std::vector<std::shared_ptr<TBaseModel>>& all) {
        Tlist<T> r;
        for (const auto& v : all) r.push_back(static_cast<const T&>(*v));
        return r;
    }
    using Seen = std::set<std::pair<const Tclass*, std::int64_t>>;
    void collect(const Tclass& c, int depth, bool changed, Seen& seen, std::vector<std::shared_ptr<TBaseModel>>& found) const;

    friend class TmsGb;
    friend class Twatch;
    /** Où est cet objet, tant qu'il existe : pour remettre ses valeurs si l'écriture en cours est annulée après son départ. */
    std::weak_ptr<TBaseModel*> alive();

    std::shared_ptr<TBaseModel*> _alive;
    bool _null = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TBaseModel;
}
