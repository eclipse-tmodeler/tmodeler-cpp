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
#include <iterator>
#include <memory>
#include <vector>

#include "../../core/Treflector.h"
#include "../base/TField.h"
#include "ListFieldGb.h"

namespace ai::tambo::tmodeler {

template <class... Ts>
class Tlist;

/**
 * Une liste d'objets cités : `ListField<Product> products;`.
 *
 *     cart.products.add(p);                       // p déjà enregistré ; l'objet est copié
 *     for (Product& p : cart.products) { … }      // lus ensemble dans la base, au premier usage
 *     Cart::tms.filter([&](auto& c) { return c.products.contains(p); });
 */
template <class T>
class ListField : public TField<ListField<T>, std::vector<T>, ListFieldGb> {
    using Base = TField<ListField<T>, std::vector<T>, ListFieldGb>;

public:
    ListField() : Base(TFtype::TEXT) {}
    using Base::operator=;

    const Tclass* getTargetModel() const override { return &Treflector::of<T>(); }
    ListField& onDemand() { ListFieldGb::onDemand(); return *this; }

    // ------------------------------------------------------------ une liste ordinaire
    /** Des copies des objets cités, dans l'ordre. */
    Tlist<T> get() const { return list(); }
    Tlist<T> list() const {
        Tlist<T> r;
        for (const auto& v : this->items()) r.push_back(static_cast<const T&>(*v));
        return r;
    }
    operator Tlist<T>() const { return list(); }
    /** -1 : le dernier. Lève `std::out_of_range` hors de la liste. */
    T& get(int index) const { return static_cast<T&>(*at(index)); }
    T& operator[](int index) const { return get(index); }
    T& first() const { return get(0); }
    T& second() const { return get(1); }
    T& last() const { return get(-1); }

    void add(const T& v) { ListFieldGb::add(std::make_shared<T>(v)); }
    void add(int index, const T& v) { ListFieldGb::add(index, std::make_shared<T>(v)); }
    /** Le même objet pour les deux : ce qu'on change dans l'un se voit dans l'autre. */
    void add(std::shared_ptr<T> v) { ListFieldGb::add(std::move(v)); }
    template <class L>
    void addAll(const L& all) { for (const auto& v : all) add(v); }
    void set(int index, const T& v) { ListFieldGb::set(index, std::make_shared<T>(v)); }
    void set(const std::vector<T>& all) { put(all, [](const T& v) { return &v; }); }
    void set(const std::vector<T*>& all) { put(all, [](const T* v) { return v; }); }
    void set(std::nullptr_t) { this->blank(); }
    bool remove(const T& v) { return ListFieldGb::remove(v); }
    T removeAt(int index) { return static_cast<const T&>(*ListFieldGb::removeAt(index)); }

    ListField& operator=(const std::vector<T>& all) { set(all); return *this; }
    ListField& operator=(const std::vector<T*>& all) { set(all); return *this; }
    ListField& operator=(std::initializer_list<T*> all) { set(std::vector<T*>(all)); return *this; }
    ListField& operator+=(const T& v) { add(v); return *this; }
    ListField& operator-=(const T& v) { remove(v); return *this; }
    ListField& defaults(const std::vector<T>& all) { set(all); return *this; }

    /** Parcourt les objets cités. */
    class iterator {
    public:
        using iterator_category = std::input_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T*;
        using reference = T&;
        iterator(std::shared_ptr<const std::vector<ListFieldGb::Item>> all, std::size_t at) : _all(std::move(all)), _at(at) {}
        T& operator*() const { return static_cast<T&>(*(*_all)[_at]); }
        T* operator->() const { return &**this; }
        iterator& operator++() { _at++; return *this; }
        iterator operator++(int) { iterator r = *this; _at++; return r; }
        friend bool operator==(const iterator& a, const iterator& b) { return a._at == b._at; }
        friend bool operator!=(const iterator& a, const iterator& b) { return a._at != b._at; }

    private:
        std::shared_ptr<const std::vector<ListFieldGb::Item>> _all;
        std::size_t _at;
    };
    iterator begin() const { return iterator(std::make_shared<const std::vector<ListFieldGb::Item>>(this->items()), 0); }
    iterator end() const { return iterator(nullptr, this->items().size()); }

    // ------------------------------------------------------------ dans une requête
    /** Les lignes dont la liste cite cet objet. */
    Tx contains(const T& v) const { return this->containsKey(v.sKey()); }
    /** Tous ces objets. */
    Tx contains(const std::vector<T>& all) const { Tx r; for (const T& v : all) r = std::move(r) && contains(v); return r; }
    Tx notContains(const T& v) const { return !contains(v); }
    /** Aucun de ces objets. */
    Tx notContains(const std::vector<T>& all) const { Tx r; for (const T& v : all) r = std::move(r) && notContains(v); return r; }

    using ListFieldGb::max;
    using ListFieldGb::min;

private:
    template <class L, class F>
    void put(const L& all, F address) {
        std::vector<ListFieldGb::Item> r;
        for (const auto& v : all) if (const T* p = address(v)) r.push_back(std::make_shared<T>(*p));
        ListFieldGb::put(r);
    }
    ListFieldGb::Item at(int index) const {
        const std::vector<ListFieldGb::Item> all = this->items();
        return all[placeOf(index, all.size())];
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::ListField;
}
