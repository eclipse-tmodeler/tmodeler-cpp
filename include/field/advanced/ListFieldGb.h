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
#include <optional>
#include <string>
#include <vector>

#include "../base/BaseField.h"

namespace ai::tambo::tmodeler {

class TBaseModel;

/** La place demandée ; négative, elle se compte depuis la fin. Lève `std::out_of_range` hors de la liste. */
std::size_t placeOf(int index, std::size_t size);

/**
 * Une liste de liens, sans leur type : tout ce que `ListField<Product>` sait faire et qui ne dépend pas de `Product`.
 * La colonne garde leurs clés signées, dans leur ordre : `[901,-3]` (positive : id du serveur ; négative : clé locale).
 * Ajouter ou retirer ne lit rien : une liste se change sans que ses objets soient en main.
 */
class ListFieldGb : public BaseField {
public:
    using Item = std::shared_ptr<TBaseModel>;

    // ------------------------------------------------------------ les clés
    KeysType ids() const;
    int size() const { return static_cast<int>(all()->size()); }
    bool exists() const override { return !empty(); }
    bool empty() const override;
    const ListFieldGb* links() const override { return this; }
    void setValue(Tany v) override;
    void loaded(Tany v) override { setValue(std::move(v)); _origin = Origin::LOADED; }
    /** Donnée par l'application ; lue dans la base ; lue, puis changée : seuls les objets qu'on a en main peuvent alors être nouveaux. */
    enum class Origin : signed char { GIVEN, LOADED, CHANGED };
    Origin origin() const { return _origin; }
    bool isJson() const override { return true; }
    std::string getTargetField() const override { return "_id"; }
    void clear() override { put({}); }
    /** Ne garde que les objets qui sont au serveur. */
    void clearLocalLinks();
    std::optional<std::int64_t> min() const;
    std::optional<std::int64_t> inf() const;
    std::optional<std::int64_t> max() const;
    std::optional<std::int64_t> sup() const;

    // ------------------------------------------------------------ les objets
    /** Les objets cités, dans l'ordre ; ceux que la base n'a plus n'y sont pas. Lus ensemble, au premier usage. */
    std::vector<Item> items() const;
    /** Ceux qu'on a déjà en main, sans rien lire. */
    std::vector<Item> held() const;
    /** On n'a pas en main tous les objets cités. */
    bool unread() const;
    void add(Item v);
    void add(int index, Item v);
    void set(int index, Item v);
    bool remove(const TBaseModel& v);
    Item removeAt(int index);
    void put(const std::vector<Item>& all);
    /** Reprend la clé que chaque objet cité a maintenant ; faux si l'un d'eux n'a jamais été enregistré. */
    bool take();
    void refresh();
    void resolveDeepLink();
    void deepLinkResolve(bool enabled) { _follow = enabled ? 1 : 0; }
    void linked(bool enabled, int left) override { _linked = enabled; _left = left; }
    bool linkedTo(const Tclass& c) const;
    /** Ses objets ne sont jamais lus avec celui qui la porte, seulement quand on les demande. */
    void onDemand() { _follow = 2; }
    bool isOnDemand() const { return _follow == 2; }

    // ------------------------------------------------------------ dans une requête
    /** Les lignes dont la liste cite cette clé. */
    Tx containsKey(std::int64_t key) const;
    Tx isEmpty() const { return Tx(this, Top::Equal, Tany(std::string("[]"))); }
    Tx isNotEmpty() const { return Tx(this, Top::NotEqual, Tany(std::string("[]"))); }

protected:
    explicit ListFieldGb(TFtype type) : BaseField(type) { _value = std::string("[]"); }
    ListFieldGb(const ListFieldGb& o);
    ListFieldGb(ListFieldGb&& o) noexcept;
    ListFieldGb& operator=(const ListFieldGb& o);
    ListFieldGb& operator=(ListFieldGb&& o) noexcept;

private:
    friend class TBaseModel;
    struct Cited { std::int64_t key = 0; Item object; };
    using All = std::vector<Cited>;
    std::shared_ptr<All> all() const;
    All& edited();
    void write(const All& all);
    void read(bool anyway) const;
    void know(const ListFieldGb& o);
    /** La place, dans [all], du rang [index] tel que l'application le compte : parmi les objets lus. */
    std::size_t spot(const All& all, int index, bool insert) const;

    /** Lue du texte de la colonne au premier usage ; partagée entre les copies tant qu'aucune ne la change. */
    mutable std::shared_ptr<All> _all;
    /** Ses objets ont été cherchés : ceux qui manquent ne sont pas dans la base. */
    mutable std::atomic<bool> _asked{ false };
    /** Son propre réglage (`-1` : aucun), puis celui de l'objet qui le porte. */
    signed char _follow = -1;
    Origin _origin = Origin::GIVEN;
    bool _linked = true;
    int _left = std::numeric_limits<int>::max();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::ListFieldGb;
}
