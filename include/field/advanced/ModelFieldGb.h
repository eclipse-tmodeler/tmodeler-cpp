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

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>

#include "../base/BaseField.h"

namespace ai::tambo::tmodeler {

class TBaseModel;

/**
 * Le lien vers un autre objet, sans son type : tout ce que `ModelField<Customer>` sait faire et qui ne dépend pas de `Customer`.
 * La colonne garde une clé signée : positive, l'id du serveur ; négative, la clé locale d'un objet qui n'est pas encore au serveur.
 */
class ModelFieldGb : public BaseField {
public:
    // ------------------------------------------------------------ la clé
    /** La clé signée ; 0 si le champ ne cite rien. */
    std::int64_t dep() const;
    /** La clé locale de l'objet cité, celle de son `_id`, qu'il soit au serveur ou non ; 0 si le champ ne cite rien, ou un objet inconnu ici. */
    std::int64_t ref() const;
    /** Il cite un objet, qu'on l'ait en main ou non. */
    bool exists() const override { return dep() != 0 || held() != nullptr; }
    const ModelFieldGb* link() const override { return this; }
    bool empty() const override { return !exists(); }
    void setValue(Tany v) override;
    void loaded(Tany v) override { setValue(std::move(v)); _loaded = true; }
    /** Lu dans la base, et inchangé depuis : le lien y est déjà noté sur l'objet cité. */
    bool isLoaded() const { return _loaded; }
    std::string getTargetField() const override { return "_id"; }
    /** Il cite un objet qui n'est pas au serveur (ou il ne cite rien). */
    bool isLocalLink() const { return dep() <= 0; }
    void clearLocalLink() { if (isLocalLink()) setValue(Tany()); }

    // ------------------------------------------------------------ l'objet
    /** On a l'objet cité : il a été donné, ou il se trouve dans la base (un lien se suit au premier usage). */
    bool available() const { return item() != nullptr; }
    /** L'objet cité ; `nullptr` s'il est inconnu. */
    std::shared_ptr<TBaseModel> item() const;
    /** Celui qu'on a déjà en main, sans rien lire. */
    std::shared_ptr<TBaseModel> held() const;
    /** Le même que [item], quand celui qui porte ce lien ne les suit pas. */
    std::shared_ptr<TBaseModel> known() const { return follow(true); }
    /** Cite cet objet, et le garde en main. */
    void cite(std::shared_ptr<TBaseModel> v);
    /** Reprend la clé que l'objet cité a maintenant ; faux s'il n'a jamais été enregistré. */
    bool take();
    /** Oublie l'objet lu : le prochain usage le relit dans la base. */
    void refresh();
    /** Suit le lien tout de suite, même si l'objet qui le porte ne les suit pas. */
    void resolveDeepLink();
    /** Faut-il suivre ce lien ? Sans réponse, c'est l'objet qui le porte qui décide. */
    void deepLinkResolve(bool enabled) { _follow = enabled ? 1 : 0; }
    void linked(bool enabled, int left) override { _linked = enabled; _left = left; }
    /** Ce lien va vers cette classe. */
    bool linkedTo(const Tclass& c) const;

protected:
    explicit ModelFieldGb(TFtype type) : BaseField(type) {}
    ModelFieldGb(const ModelFieldGb& o);
    ModelFieldGb(ModelFieldGb&& o) noexcept;
    ModelFieldGb& operator=(const ModelFieldGb& o);
    ModelFieldGb& operator=(ModelFieldGb&& o) noexcept;
    /** Un objet neuf, pour ne jamais rendre d'adresse vide : `order.customer.get()` d'une commande sans client. */
    std::shared_ptr<TBaseModel> orBlank() const;

private:
    friend class TBaseModel;
    /** Où en est la recherche de l'objet cité ; MISSING : cherché, il n'est pas dans la base. */
    enum Found : signed char { UNKNOWN, KNOWN, MISSING };
    std::shared_ptr<TBaseModel> follow(bool anyway) const;
    void know(const ModelFieldGb& o);
    void forget();

    /** L'objet cité ([_found] vaut alors KNOWN), ou un objet neuf rendu à sa place. */
    mutable std::shared_ptr<TBaseModel> _item;
    /** Un même objet peut être lu par deux fils à la fois : [_item] est écrit avant [_found], et n'est lu qu'après. */
    mutable std::atomic<Found> _found{ UNKNOWN };
    /** Son propre réglage (`-1` : aucun), puis celui de l'objet qui le porte. */
    signed char _follow = -1;
    bool _linked = true, _loaded = false;
    int _left = std::numeric_limits<int>::max();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::ModelFieldGb;
}
