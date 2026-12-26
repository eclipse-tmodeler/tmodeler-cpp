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
#include <optional>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#include "../../core/Treflector.h"
#include "../../security/TSecure.h"
#include "BaseField.h"

namespace ai::tambo::tmodeler {

class FloatField;
class IntField;

/** Le champ [D] accepte-t-il une valeur [V] ? Oui s'il sait l'écrire dans sa colonne (`column`). */
template <class D, class V, class = void>
struct Tholds : std::false_type {};
template <class D, class V>
struct Tholds<D, V, std::void_t<decltype(std::declval<const D&>().column(std::declval<const V&>()))>> : std::bool_constant<!std::is_base_of_v<BaseField, V>> {};
template <class D, class V>
using Taccepts = std::enable_if_t<Tholds<D, V>::value, int>;

/** La valeur C++ d'une colonne ; la valeur neutre (0, « », faux) quand elle est absente. */
template <class T>
T valueOf(const Tany& v) {
    if constexpr (std::is_same_v<T, std::string>) return cellText(v);
    else {
        if (auto i = std::get_if<std::int64_t>(&v)) return static_cast<T>(*i);
        if (auto d = std::get_if<double>(&v)) return static_cast<T>(*d);
        return T();
    }
}

/**
 * Un champ : [D] est sa classe (`IntField`), [T] le type de sa valeur (`std::int64_t`), [Base] ce qui le porte (un lien a la sienne).
 * Tout ce qu'on peut écrire à côté d'un champ, et toutes les conditions qu'on peut en tirer, sont ici.
 */
template <class D, class T, class Base = BaseField>
class TField : public Base {
public:
    using Value = T;

    explicit TField(TFtype type) : Base(type) { born(); }
    TField(const TField& o) : Base(o) { born(&o); }
    TField(TField&& o) noexcept : Base(std::move(o)) { born(&o); }
    TField& operator=(const TField&) = default;
    TField& operator=(TField&&) noexcept = default;

    // ------------------------------------------------------------ la valeur
    /** La valeur ; neutre (0, « », faux) quand elle est absente : [exists] le dit. */
    T get() const { return self().fromColumn(this->_secured ? this->opened("") : this->_value); }
    T get(T otherwise) const { return self().exists() ? self().get() : otherwise; }
    std::optional<T> opt() const { return self().exists() ? std::optional<T>(self().get()) : std::nullopt; }
    operator T() const { return self().get(); }
    /** Ce que vaut une colonne de ce champ. */
    T fromColumn(const Tany& cell) const { return valueOf<T>(cell); }
    using Base::exists;
    /** `r.city.exists([](auto& v) { … })` : seulement si la valeur est là. */
    template <class F>
    auto exists(F&& block) const -> decltype(block(std::declval<T&>()), bool()) {
        if (!self().exists()) return false;
        T v = self().get();
        block(v);
        return true;
    }

    template <class V, Taccepts<D, V> = 0>
    void set(const V& v) { this->assign(self().column(v)); }
    void set(std::nullptr_t) { this->blank(); }
    template <class V, Taccepts<D, V> = 0>
    D& operator=(const V& v) { self().set(v); return self(); }
    template <class V, Taccepts<D, V> = 0>
    D& operator=(const std::optional<V>& v) { if (v) self().set(*v); else this->blank(); return self(); }
    /** Vide la colonne au prochain enregistrement. */
    D& operator=(std::nullptr_t) { this->blank(); return self(); }
    /** D'un autre genre de champ : `cart.total = item.quantity`. */
    template <class F, std::enable_if_t<std::is_base_of_v<BaseField, F> && !std::is_same_v<F, D> && Tholds<D, typename F::Value>::value, int> = 0>
    D& operator=(const F& f) { if (f.exists()) self().set(f.get()); else this->blank(); return self(); }

    // ------------------------------------------------------------ les réglages
    D& len(int max) { this->edit().maxLen = max; return self(); }
    template <class V, Taccepts<D, V> = 0>
    D& defaults(const V& v) {
        self().setValue(self().column(v));
        this->edit().defaults = this->_value;
        return self();
    }
    D& onDelete(TF v) { this->edit().onDelete = v; return self(); }
    D& constraint(TF v, bool on = true) {
        if (on) this->edit().constraints.addIfNotExist(v);
        else if (this->getConstraints().has(v)) this->edit().constraints.removeIfExist(v);
        return self();
    }
    template <class... Args>
    D& constraints(Args... args) { (constraint(args), ...); return self(); }
    D& primaryKey(bool v = true) { return constraint(TF::PRIMARY_KEY, v); }
    D& autoIncrement(bool v = true) { return constraint(TF::AUTOINCREMENT, v); }
    D& notNull(bool v = true) { return constraint(TF::NOT_NULL, v); }
    D& nullable(bool v = true) { return notNull(!v); }
    D& unique(bool v = true) { return constraint(TF::UNIQUE, v); }
    D& foreignKey(bool v = true) { return constraint(TF::FOREIGN_KEY, v); }
    D& defaultValue(bool v = true) { return constraint(TF::DEFAULT, v); }
    D& indexed(bool v = true) { return constraint(TF::INDEX, v); }
    D& check(bool v = true) { return constraint(TF::CHECK, v); }
    /**
     * Une règle à respecter pour être enregistré, écrite comme un filtre : `IntField().check([](auto& v) { return v >= 0; })`.
     * Une valeur absente ne viole aucune règle. La règle n'est pas écrite dans la table : en ajouter une ne touche à aucune base.
     */
    template <class F, class = std::enable_if_t<std::is_convertible_v<std::invoke_result_t<F, D&>, Tx>>>
    D& check(F rule) { return check("", std::move(rule)); }
    /** La même, avec un nom qui sera dit dans l'erreur : `IntField().check("chk_age", [](auto& v) { return v >= 18; })`. */
    template <class F, class = std::enable_if_t<std::is_convertible_v<std::invoke_result_t<F, D&>, Tx>>>
    D& check(std::string name, F rule) {
        this->edit().rules.push_back({ std::move(name), [rule = std::move(rule)](void* f) -> Tx { return rule(static_cast<D&>(*static_cast<BaseField*>(f))); } });
        return self();
    }

    // ------------------------------------------------------------ chiffré (TVault)
    /**
     * Champ chiffré : `TextField content = TextField().secure(TSymmetric());`. `m.content = "clair"` chiffre, `m.content.get()` déchiffre ;
     * la colonne est un texte qui ne contient que le chiffré.
     */
    template <class S, class = std::enable_if_t<std::is_base_of_v<TSecure, S>>>
    D& secure(const S& scheme) { this->seal(std::make_shared<const S>(scheme)); return self(); }
    /** Pour qui sera chiffrée la prochaine écriture : `m.content.to(user2) = "Bonjour"`. */
    D& to(const TNodeRef& node) { this->edit().to = node.id; return self(); }
    /** Écrit [v] chiffrée pour [node] : `m.content.secure("Bonjour", user2)`. */
    template <class V, Taccepts<D, V> = 0>
    D& secure(const V& v, const TNodeRef& node) { to(node); self().set(v); return self(); }
    /** La valeur en clair, lue par le nœud connecté, ou par [node] ; rien s'il n'a pas le droit de lire. */
    std::optional<T> read() const { return readable(""); }
    std::optional<T> read(const TNodeRef& node) const { return readable(node.id); }

    // ------------------------------------------------------------ les conditions
    template <class V, Taccepts<D, V> = 0>
    Tx operator==(const V& v) const { return equal(self().column(v)); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator!=(const V& v) const { return different(self().column(v)); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator==(const std::optional<V>& v) const { return equal(v ? self().column(*v) : Tany()); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator!=(const std::optional<V>& v) const { return different(v ? self().column(*v) : Tany()); }
    Tx operator==(std::nullptr_t) const { return this->isNull(); }
    Tx operator!=(std::nullptr_t) const { return !this->isNull(); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator>(const V& v) const { return Tx(this, Top::GreaterThan, self().column(v)); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator<(const V& v) const { return Tx(this, Top::LessThan, self().column(v)); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator>=(const V& v) const { return Tx(this, Top::GreaterThanEqual, self().column(v)); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator<=(const V& v) const { return Tx(this, Top::LessThanEqual, self().column(v)); }

    /** `LIKE` : `%` = n'importe quoi, `_` = un caractère. */
    Tx like(const std::string& pattern) const { return Tx(this, Top::Like, Tany(pattern)); }
    Tx operator%(const std::string& pattern) const { return like(pattern); }

    /** Parmi ces valeurs : `r.city.into({ "Douala", "Kribi" })`. Aucune valeur : aucune ligne. */
    template <class V, Taccepts<D, V> = 0>
    Tx into(const std::vector<V>& all) const {
        std::vector<Tany> r;
        r.reserve(all.size());
        for (const V& v : all) r.push_back(self().column(v));
        return Tx(this, Top::In, std::move(r));
    }
    template <class V, Taccepts<D, V> = 0>
    Tx into(std::initializer_list<V> all) const { return into(std::vector<V>(all)); }
    template <class V>
    auto outOf(const std::vector<V>& all) const { return !into(all); }
    template <class V>
    auto outOf(std::initializer_list<V> all) const { return !into(all); }
    template <class V, Taccepts<D, V> = 0>
    Tx operator>>=(const std::vector<V>& all) const { return into(all); }
    /** Un intervalle, ses deux bouts compris : `o.total.between(40.0, 120.0)`. */
    template <class V, class W, Taccepts<D, V> = 0, Taccepts<D, W> = 0>
    Tx between(const V& from, const W& to) const { return *this >= from && *this <= to; }

    /** Le tri, montant ou descendant : `+r.city && -r.length`. */
    Tx operator+() const { return Tx(this, Top::Asc); }
    Tx operator-() const { return Tx(this, Top::Desc); }

    // ------------------------------------------------------------ les calculs
    // Chacun rend une COPIE marquée du champ : la variable, partagée par toutes les conditions, n'est jamais modifiée.
    D max() const { return marked(Top::Max); }
    D min() const { return marked(Top::Min); }
    D sum() const { return marked(Top::Sum); }
    /** La moyenne est toujours un nombre à virgule. */
    template <class F = FloatField>
    F avg() const { F f; BaseField::mark(f, *this, Top::Avg); return f; }
    /** Un nombre de lignes est toujours un entier, quel que soit le champ compté. */
    template <class F = IntField>
    F count() const { F f; BaseField::mark(f, *this, Top::Count); return f; }
    template <class F = IntField>
    F countDistinct() const { F f; BaseField::mark(f, *this, Top::CountDistinct); return f; }

    /** Le texte de la valeur ; vide quand elle est absente. */
    std::string toString() const { return cellText(this->_value); }

protected:
    std::optional<T> readable(const std::string& node) const {
        const Tany v = this->_secured ? this->opened(node) : this->_value;
        return absent(v) ? std::nullopt : std::optional<T>(self().fromColumn(v));
    }
    D& self() { return static_cast<D&>(*this); }
    const D& self() const { return static_cast<const D&>(*this); }
    D marked(Top op, std::string script = "") const {
        D f(self());
        BaseField::mark(f, *this, op, std::move(script));
        return f;
    }
    Tx equal(Tany v) const { return absent(v) ? this->isNull() : Tx(this, Top::Equal, std::move(v)); }
    Tx different(Tany v) const { return absent(v) ? !this->isNull() : Tx(this, Top::NotEqual, std::move(v)); }

private:
    void born(const TField* from = nullptr) const { Treleve::note(static_cast<const BaseField*>(this), sizeof(D), typeid(D), static_cast<const BaseField*>(from)); }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::base {
    using ::ai::tambo::tmodeler::TField;
}
