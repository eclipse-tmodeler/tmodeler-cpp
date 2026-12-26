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

#include "EnumField.h"

namespace ai::tambo::tmodeler {

/** Les codes écrits dans une colonne : `["GUEST","USER"]`, ou `GUEST,USER`. Et l'inverse, toujours en liste JSON. */
std::vector<std::string> codesOf(const std::string& text);
std::string codesText(const std::vector<std::string>& codes);
/** La place demandée ; négative, elle se compte depuis la fin. Lève `std::out_of_range` hors de la liste. */
std::size_t placeOf(int index, std::size_t size);

/** Plusieurs valeurs d'une liste, chacune une fois : `EnumsField<Role> roles;`. */
template <class E>
class EnumsField : public TField<EnumsField<E>, std::vector<E>> {
    using Base = TField<EnumsField<E>, std::vector<E>>;

public:
    EnumsField() : Base(TFtype::TEXT) { this->_value = std::string("[]"); }
    /** Avec ses propres codes, comme [EnumField]. */
    explicit EnumsField(const std::function<std::string(E)>& code) : EnumsField() { this->edit().more = std::make_shared<const Tenum<E>>(Tenum<E>::of(), code); }
    using Base::operator=;
    EnumsField& operator=(std::initializer_list<E> all) { this->set(std::vector<E>(all)); return *this; }

    bool isJson() const override { return true; }
    Tany column(const std::vector<E>& all) const {
        std::vector<std::string> r;
        for (const E& v : all) r.push_back(codes().code(v));
        return Tany(codesText(r));
    }
    std::vector<E> fromColumn(const Tany& cell) const {
        std::vector<E> r;
        for (const std::string& c : codesOf(cellText(cell))) if (auto v = codes().find(c)) r.push_back(*v);
        return r;
    }
    void setValue(Tany v) override { this->_value = this->_secured ? std::move(v) : column(fromColumn(v)); }
    bool empty() const override { return this->get().empty(); }
    const Tenum<E>& codes() const {
        const auto& own = this->settings().more;
        return own ? *static_cast<const Tenum<E>*>(own.get()) : Tenum<E>::of();
    }

    // ------------------------------------------------------------ une liste ordinaire
    using Base::get;
    using Base::set;
    /** -1 : le dernier. */
    E get(int index) const { const std::vector<E> all = this->get(); return all[placeOf(index, all.size())]; }
    E operator[](int index) const { return get(index); }
    void set(int index, E v) { std::vector<E> all = this->get(); all[placeOf(index, all.size())] = v; this->set(all); }
    /** Faux s'il y est déjà. */
    bool add(E v) {
        std::vector<E> all = this->get();
        if (at(all, v) != all.end()) return false;
        all.push_back(v);
        this->set(all);
        return true;
    }
    void add(int index, E v) {
        std::vector<E> all = this->get();
        if (at(all, v) != all.end()) return;
        all.insert(all.begin() + static_cast<std::ptrdiff_t>(index == static_cast<int>(all.size()) ? all.size() : placeOf(index, all.size())), v);
        this->set(all);
    }
    bool addAll(const std::vector<E>& more) { bool r = false; for (const E& v : more) r = add(v) || r; return r; }
    bool remove(E v) {
        std::vector<E> all = this->get();
        const auto it = at(all, v);
        if (it == all.end()) return false;
        all.erase(it);
        this->set(all);
        return true;
    }
    E removeAt(int index) {
        std::vector<E> all = this->get();
        const auto it = all.begin() + static_cast<std::ptrdiff_t>(placeOf(index, all.size()));
        const E v = *it;
        all.erase(it);
        this->set(all);
        return v;
    }
    void clear() override { this->set(std::vector<E>()); }
    E first() const { return get(0); }
    E second() const { return get(1); }
    E last() const { return get(-1); }
    int size() const { return static_cast<int>(this->get().size()); }
    EnumsField& operator+=(E v) { add(v); return *this; }
    EnumsField& operator-=(E v) { remove(v); return *this; }

    // ------------------------------------------------------------ dans une requête
    /** Les lignes qui ont cette valeur : `u.roles.contains(Role::USER)`. Les guillemets bornent le code. */
    Tx contains(E v) const { return Tx(this, Top::Like, Tany("%\"" + codes().code(v) + "\"%")); }
    /** Toutes ces valeurs. */
    Tx contains(const std::vector<E>& all) const { Tx r; for (const E& v : all) r = std::move(r) && contains(v); return r; }
    Tx notContains(E v) const { return !contains(v); }
    /** Aucune de ces valeurs. */
    Tx notContains(const std::vector<E>& all) const { Tx r; for (const E& v : all) r = std::move(r) && notContains(v); return r; }
    Tx isEmpty() const { return Tx(this, Top::Equal, Tany(std::string("[]"))); }
    Tx isNotEmpty() const { return Tx(this, Top::NotEqual, Tany(std::string("[]"))); }

private:
    static typename std::vector<E>::iterator at(std::vector<E>& all, E v) {
        auto it = all.begin();
        while (it != all.end() && !(*it == v)) ++it;
        return it;
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::EnumsField;
}
