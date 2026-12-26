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

#include <initializer_list>
#include <memory>
#include <vector>

#include "../../core/Treflector.h"
#include "../base/TField.h"
#include "ModelFieldGb.h"

namespace ai::tambo::tmodeler {

/**
 * Un lien vers un autre objet : `ModelField<Customer> customer;`.
 *
 *     order.customer = c;                       // cite c, déjà enregistré ; l'objet est copié
 *     order.customer->name.get();               // lu dans la base au premier usage
 *     Order::tms.with<Customer>(o, c).filter(o.customer == c && c.city == "Douala");
 *
 * Un lien absent rend un objet vide, sans erreur : `exists()` et `available()` le disent.
 */
template <class T>
class ModelField : public TField<ModelField<T>, T, ModelFieldGb> {
    using Base = TField<ModelField<T>, T, ModelFieldGb>;

public:
    ModelField() : Base(TFtype::INTEGER) { this->foreignKey(); }
    using Base::operator=;

    const Tclass* getTargetModel() const override { return &Treflector::of<T>(); }

    // ------------------------------------------------------------ l'objet cité
    T& get() const { return static_cast<T&>(*this->orBlank()); }
    T* operator->() const { return &get(); }
    T& operator*() const { return get(); }
    operator T() const { return get(); }
    T model() const { return get(); }
    /** Une copie de l'objet cité ; rien s'il est inconnu. */
    std::optional<T> opt() const { return this->available() ? std::optional<T>(get()) : std::nullopt; }
    using Base::exists;
    /** Seulement si l'objet cité est là : `o.customer.exists([](auto& c) { … })`. */
    template <class F, class = std::enable_if_t<std::is_invocable_v<F, T&>>>
    bool exists(F&& block) const { if (!this->available()) return false; block(get()); return true; }

    using Base::set;
    void set(const T& v) { this->cite(std::make_shared<T>(v)); }
    /** Le même objet pour les deux : ce qu'on change dans l'un se voit dans l'autre. */
    void set(std::shared_ptr<T> v) { if (v) this->cite(std::move(v)); else this->blank(); }
    void set(const T* v) { if (v) set(*v); else this->blank(); }
    ModelField& operator=(const T& v) { set(v); return *this; }
    ModelField& operator=(std::shared_ptr<T> v) { set(std::move(v)); return *this; }
    ModelField& operator=(const T* v) { set(v); return *this; }
    ModelField& operator=(T* v) { set(v); return *this; }
    ModelField& defaults(const T& v) { set(v); return *this; }
    /** Accepté pour les anciens programmes ; sans effet : l'objet cité est toujours gardé une fois lu. */
    ModelField& cache(bool = true) { return *this; }
    T* getCache() const { return static_cast<T*>(this->held().get()); }

    // ------------------------------------------------------------ dans une requête
    /** Une clé signée, telle que la colonne la garde. */
    template <class V, std::enable_if_t<std::is_integral_v<V>, int> = 0>
    Tany column(const V& key) const { return key == 0 ? Tany() : Tany(static_cast<std::int64_t>(key)); }
    using Base::operator==;
    using Base::operator!=;
    /** [v] est une variable de la requête : c'est le lien entre les deux. Sinon, les lignes qui citent cet objet-là. */
    Tx operator==(const T& v) const { return cites(v); }
    Tx operator!=(const T& v) const { return !cites(v); }
    Tx into(const std::vector<T>& all) const {
        std::vector<Tany> keys;
        for (const T& v : all) keys.push_back(Tany(v.sKey()));
        return Tx(this, Top::In, std::move(keys));
    }
    Tx into(const std::vector<std::int64_t>& keys) const { return Tx(this, Top::In, std::vector<Tany>(keys.begin(), keys.end())); }
    Tx into(std::initializer_list<T> all) const { return into(std::vector<T>(all)); }
    template <class L>
    Tx outOf(const L& all) const { return !into(all); }

private:
    Tx cites(const T& v) const {
        const std::int64_t key = v.sKey();
        Tx x(this, Top::Equal, key == 0 ? Tany() : Tany(key));
        x.item = &v;
        return x;
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::ModelField;
}
