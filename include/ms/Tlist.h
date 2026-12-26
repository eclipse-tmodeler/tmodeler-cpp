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

#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "../core/Json.h"
#include "../field/advanced/ListFieldGb.h"
#include "TmsGb.h"

namespace ai::tambo::tmodeler {

template <class... Ts>
class Tms;
template <class T>
class TFlow;

namespace detail {
/** Une ligne : l'objet lui-même, ou un objet par modèle quand la requête en lit plusieurs. */
template <class... Ts>
struct Row { using type = std::tuple<Ts...>; };
template <class T>
struct Row<T> { using type = T; };

/** Le résultat d'une lambda appelée avec ces objets ; `void` si elle ne les accepte pas. */
template <class Void, class F, class... A>
struct Answer { using type = void; };
template <class F, class... A>
struct Answer<std::void_t<std::invoke_result_t<F, A...>>, F, A...> { using type = std::decay_t<std::invoke_result_t<F, A...>>; };
template <class F, class... A>
using AnswerOf = typename Answer<void, F, A...>::type;
} // namespace detail

/** Reçoit ce que rend un envoi au serveur ; `nullptr` si l'envoi a échoué. */
template <class T>
using ResultItemsCallback = std::function<void(const Tlist<T>* items)>;
/** Reçoit le flux que le serveur a rempli ; `nullptr` si la demande n'a pas pu partir. À copier pour le garder : une copie est le même flux. */
template <class T>
using ResultItemFlowCallback = std::function<void(TFlow<T>* flow)>;

/**
 * Ce que rend une requête : une liste ordinaire (`std::vector`) qui sait aussi continuer la requête.
 *
 *     Tlist<Order> all = Order::tms.with(o).filter(o.total > 100).order(-o.date);
 *     Tlist<Order, Customer> both = Order::tms.with<Customer>(o, c).filter(o.customer == c);
 *     for (Customer& who : both.select<Customer>()) { … }
 *
 * Quand un modèle n'a pas de vis-à-vis (`join(LEFT)`), son objet est vide : `isNull()` est vrai.
 */
template <class... Ts>
class Tlist : public std::vector<typename detail::Row<Ts...>::type> {
public:
    using T = std::tuple_element_t<0, std::tuple<Ts...>>;
    using ValueType = typename detail::Row<Ts...>::type;
    using BaseType = ValueType;
    using BaseVector = std::vector<ValueType>;
    static constexpr bool ALONE = sizeof...(Ts) == 1;

    Tlist() = default;
    Tlist(const BaseVector& all) : BaseVector(all) {}
    Tlist(BaseVector&& all) : BaseVector(std::move(all)) {}
    Tlist(std::initializer_list<ValueType> all) : BaseVector(all) {}
    explicit Tlist(std::shared_ptr<Tquery> query) : _query(std::move(query)) {}
    explicit Tlist(const std::shared_ptr<Tms<Ts...>>& tms) : _query(tms ? tms->asked() : nullptr) {}
    Tlist(const std::shared_ptr<Tms<Ts...>>& tms, const BaseVector& all) : BaseVector(all), _query(tms ? tms->asked() : nullptr) {}

    // ------------------------------------------------------------ une liste ordinaire
    /** -1 : le dernier. Lève `std::out_of_range` hors de la liste. */
    ValueType& get(int index) { return (*this)[placeOf(index, this->size())]; }
    const ValueType& get(int index) const { return (*this)[placeOf(index, this->size())]; }
    /** L'objet de ce modèle, à cette ligne. */
    template <class Sp>
    Sp& get(int index) { return part<Sp>(get(index)); }
    template <class Sp>
    const Sp& get(int index) const { return part<Sp>(get(index)); }
    /** Le premier ; dans une liste vide, un objet vide (`isNull()`). */
    ValueType& first() & { return this->empty() ? none() : this->front(); }
    const ValueType& first() const & { return this->empty() ? none() : this->front(); }
    ValueType first() && { return this->empty() ? none() : std::move(this->front()); }
    ValueType& second() & { return this->size() < 2 ? none() : (*this)[1]; }
    ValueType second() && { return this->size() < 2 ? none() : std::move((*this)[1]); }
    ValueType& last() & { return this->empty() ? none() : this->back(); }
    const ValueType& last() const & { return this->empty() ? none() : this->back(); }
    ValueType last() && { return this->empty() ? none() : std::move(this->back()); }
    ValueType first_cp() const { return first(); }
    template <class Sp>
    Sp& first() & { return part<Sp>(first()); }
    template <class Sp>
    Sp first() && { return part<Sp>(this->empty() ? none() : this->front()); }
    template <class Sp>
    Sp& last() & { return part<Sp>(last()); }
    template <class Sp>
    Sp last() && { return part<Sp>(this->empty() ? none() : this->back()); }

    void add(const ValueType& v) { this->push_back(v); }
    void add(ValueType&& v) { this->push_back(std::move(v)); }
    void add(int index, const ValueType& v) { this->insert(this->begin() + (index == static_cast<int>(this->size()) ? index : static_cast<std::ptrdiff_t>(placeOf(index, this->size()))), v); }
    void addAll(const BaseVector& all) { this->insert(this->end(), all.begin(), all.end()); }
    void set(int index, const ValueType& v) { get(index) = v; }
    void remove(int index) { this->erase(this->begin() + static_cast<std::ptrdiff_t>(placeOf(index, this->size()))); }
    /** Retire le premier qui lui est égal ; faux s'il n'y en a pas. */
    bool remove(const ValueType& v) {
        const int at = indexOf(v);
        if (at >= 0) remove(at);
        return at >= 0;
    }
    bool contains(const ValueType& v) const { return indexOf(v) >= 0; }
    int indexOf(const ValueType& v) const {
        for (std::size_t i = 0; i < this->size(); i++) if ((*this)[i] == v) return static_cast<int>(i);
        return -1;
    }
    /** La place de l'objet qui a cette clé locale. */
    int indexOf(int key) const {
        for (std::size_t i = 0; i < this->size(); i++) if (head((*this)[i])._id.get() == key) return static_cast<int>(i);
        return -1;
    }
    int lastIndexOf(const ValueType& v) const {
        for (std::size_t i = this->size(); i > 0; i--) if ((*this)[i - 1] == v) return static_cast<int>(i - 1);
        return -1;
    }
    bool isEmpty() const { return this->empty(); }
    bool isNotEmpty() const { return !this->empty(); }
    void clearAll() { this->clear(); }
    /** De [from] à [to], sans [to]. */
    Tlist subList(std::size_t from, std::size_t to) const {
        if (from > to || to > this->size()) throw std::out_of_range("de " + std::to_string(from) + " à " + std::to_string(to) + " : la liste a " + std::to_string(this->size()) + " éléments");
        Tlist r(_query);
        r.assign(this->begin() + static_cast<std::ptrdiff_t>(from), this->begin() + static_cast<std::ptrdiff_t>(to));
        return r;
    }
    BaseVector vector() const { return *this; }
    /** Les clés locales de ses objets ; du premier modèle, quand il y en a plusieurs. */
    KeysType keys() const {
        KeysType r;
        for (const ValueType& v : *this) r.push_back(head(v)._id.get());
        return r;
    }
    Tlist operator+(const Tlist& more) const { Tlist r = *this; r.addAll(more); return r; }

    // ------------------------------------------------------------ choisir dans la mémoire
    /** Les objets d'un modèle, ou de plusieurs, sans les lignes où il n'y en a pas. */
    template <class U, class... More>
    Tlist<U, More...> select() const {
        Tlist<U, More...> r;
        for (const ValueType& v : *this) {
            if constexpr (sizeof...(More) == 0) { if (!part<U>(v).isNull()) r.push_back(part<U>(v)); }
            else r.emplace_back(part<U>(v), part<More>(v)...);
        }
        return r;
    }
    /** `[](auto& c) { return c.age.get() > 18; }` choisit dans cette liste ; `[](auto& c) { return c.age > 18; }`, une condition, relance la requête. */
    template <class F, class A = detail::AnswerOf<const F&, Ts&...>, class = std::enable_if_t<!std::is_void_v<A> && !std::is_same_v<std::decay_t<F>, Tx>>>
    Tlist filter(const F& ask) const {
        if constexpr (std::is_same_v<A, bool>) {
            Tlist r(_query);
            for (const ValueType& v : *this) if (told(ask, const_cast<ValueType&>(v), std::index_sequence_for<Ts...>{})) r.push_back(v);
            return r;
        }
        else return tms().filter(ask);
    }
    /** Des copies sans clé de ceux que [keep] accepte. */
    template <class F>
    Tlist clone(const F& keep) const {
        Tlist r(_query);
        for (const ValueType& v : *this) {
            ValueType c = v;
            head(c).clone();
            if (keep(c)) r.push_back(std::move(c));
        }
        return r;
    }

    // ------------------------------------------------------------ continuer la requête
    /** Le gestionnaire, avec la requête qui a rendu cette liste. */
    Tms<Ts...> tms() const { return Tms<Ts...>(_query); }
    void tms(const std::shared_ptr<Tms<Ts...>>& v) { _query = v ? v->asked() : nullptr; }
    Tlist filter() const { return tms().filter(); }
    Tlist filter(const Tx& tx) const { return tms().filter(tx); }
    Tlist merge(const Tx& tx) const { return tms().merge(tx); }
    template <class... More>
    Tlist order(const Tx& tx, const More&... next) const { return tms().order(tx, next...); }
    template <class... Fields>
    Tlist group(const Fields&... fields) const { return tms().group(fields...); }
    /** [size] lignes au plus, après en avoir passé [offset]. */
    Tlist sub(int size, int offset = 0) const { return tms().sub(size, offset); }
    Tlist limit(int size) const { return sub(size); }
    /** Lit maintenant : à appeler après `lazy()`. */
    Tlist build() const { return tms().build(); }
    std::string build4server() const { return tms().build4server(); }

    // ------------------------------------------------------------ tous ses objets d'un coup
    int save(bool fromServer = false) { return tms().save(fromServer, *this); }
    int del(bool fromServer = false) { return tms().del(fromServer, *this); }
    /** Les demande de nouveau au serveur ; rend ceux de l'appareil en attendant. */
    Tlist refresh(ResultItemsCallback<T> result = nullptr) const { return Tms<Ts...>().refresh(*this, std::move(result)); }
    void operator()(ResultItemsCallback<T> result) const { Tms<Ts...>().refresh(*this, std::move(result)); }
    Tlist& serve(ResultItemsCallback<T> result = nullptr) { tms().serve(*this, std::move(result)); return *this; }

    // ------------------------------------------------------------ demander au serveur ce que dit cette requête
    /** `Book::tms.filter(…).build([](const Tlist<Book>* all) { … })` : tout ce qu'il a. */
    void build(ResultItemsCallback<T> result) const { tms().ask(false, std::move(result)); }
    /** Seulement ce qui a changé depuis la dernière fois. */
    void pull(ResultItemsCallback<T> result) const { tms().ask(true, std::move(result)); }
    /** Supprime sur le serveur tout ce que dit cette requête. */
    const Tlist& deleteCmd(ResultItemsCallback<T> result) const { tms().askDelete({}, std::move(result)); return *this; }
    /** Supprime ces objets sur le serveur ; dans une liste vide, tout ce que dit la requête. */
    const Tlist& del(ResultItemsCallback<T> result) const { tms().askDelete(keys(), std::move(result)); return *this; }

    // ------------------------------------------------------------ la même chose, par un flux : `#include <scheduler/TFlow.h>`
    /** La réponse ira dans ce flux, au lieu d'être lue d'un coup. */
    Tlist asFlow(const TFlow<T>& flow) const {
        Tlist r = *this;
        r._query = tms().open();
        r._query->flow = flow.gb();
        return r;
    }
    Tlist collectAsFlow(const TFlow<T>& flow) const { return asFlow(flow); }
    /** La demande est faite par cette fonctionnalité. */
    Tlist asFeature(const std::shared_ptr<TFeatureGb>& feature) const {
        Tlist r = *this;
        r._query = tms().open();
        r._query->feature = feature;
        return r;
    }
    Tlist executeAsFeature(const std::shared_ptr<TFeatureGb>& feature) const { return asFeature(feature); }
    void serveAsFlow(ResultItemFlowCallback<T> result) const { serveAsFlow(newFlow(), std::move(result)); }
    void serveAsFlow(const TFlow<T>& flow, ResultItemFlowCallback<T> result) const { asFlow(flow).serve(filled(flow, std::move(result))); }
    void buildAsFlow(ResultItemFlowCallback<T> result) const { buildAsFlow(newFlow(), std::move(result)); }
    void buildAsFlow(const TFlow<T>& flow, ResultItemFlowCallback<T> result) const { asFlow(flow).build(filled(flow, std::move(result))); }
    void pullAsFlow(ResultItemFlowCallback<T> result) const { pullAsFlow(newFlow(), std::move(result)); }
    void pullAsFlow(const TFlow<T>& flow, ResultItemFlowCallback<T> result) const { asFlow(flow).pull(filled(flow, std::move(result))); }

    // ------------------------------------------------------------ en JSON
    /** `[{…},{…}]` ; quand la requête lit plusieurs modèles, `[[{…},{…}],…]`. */
    std::string data() const { return data(nullptr, nullptr); }
    std::string data(const std::vector<std::string>* includes, const std::vector<std::string>* excludes) const {
        std::string r = "[";
        for (const ValueType& v : *this) {
            if (r.size() > 1) r += ",";
            if constexpr (ALONE) r += v.data(includes, excludes);
            else {
                std::string row;
                std::apply([&](const Ts&... o) { ((row += (row.empty() ? "" : ",") + o.data(includes, excludes)), ...); }, v);
                r += "[" + row + "]";
            }
        }
        return r + "]";
    }

private:
    static const T& head(const ValueType& v) { if constexpr (ALONE) return v; else return std::get<0>(v); }
    static T& head(ValueType& v) { if constexpr (ALONE) return v; else return std::get<0>(v); }
    template <class Sp>
    static const Sp& part(const ValueType& v) { if constexpr (ALONE) return static_cast<const Sp&>(v); else return std::get<Sp>(v); }
    template <class Sp>
    static Sp& part(ValueType& v) { if constexpr (ALONE) return static_cast<Sp&>(v); else return std::get<Sp>(v); }
    template <class F, std::size_t... Is>
    static bool told(const F& ask, ValueType& v, std::index_sequence<Is...>) {
        if constexpr (ALONE) return ask(v);
        else return ask(std::get<Is>(v)...);
    }
    ValueType& none() const {
        _none = std::make_shared<ValueType>();
        if constexpr (ALONE) _none->null(true);
        else std::apply([](Ts&... o) { (o.null(true), ...); }, *_none);
        return *_none;
    }

    static TFlow<T> newFlow() { return TFlow<T>(Tms<T>(), TFlow<T>::Mode::MANUAL, 25); }
    static ResultItemsCallback<T> filled(const TFlow<T>& flow, ResultItemFlowCallback<T> result) {
        return [flow, result = std::move(result)](const Tlist<T>* items) {
            TFlow<T> mine = flow;
            if (result) result(items ? &mine : nullptr);
        };
    }

    std::shared_ptr<Tquery> _query;
    /** Rendu à la place d'une ligne qui n'existe pas. */
    mutable std::shared_ptr<ValueType> _none;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::result {
    using ::ai::tambo::tmodeler::ResultItemsCallback;
    using ::ai::tambo::tmodeler::Tlist;
}
