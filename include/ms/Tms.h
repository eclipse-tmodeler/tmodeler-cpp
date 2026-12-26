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
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "../core/Tob.h"
#include "../db/TdbAtomic.h"
#include "../model/TModelRegistry.h"
#include "Tlist.h"
#include "TmsGb.h"
#include "ext/TmsCalc.h"
#include "ext/TmsMerge.h"

namespace ai::tambo::tmodeler {

namespace detail {

template <class V>
inline constexpr bool isModel = std::is_base_of_v<TBaseModel, V>;

/** Range dans [all] l'adresse de chaque objet donné : un objet, un pointeur, ou une liste de l'un ou de l'autre. */
template <class V>
void gather(TmsGb::Items& all, V& v) {
    using D = std::remove_cv_t<V>;
    if constexpr (isModel<D>) {
        static_assert(!std::is_const_v<V>, "TModeler : enregistrer un objet lui donne une cle, il ne peut pas etre const");
        all.push_back(&v);
    }
    else if constexpr (std::is_pointer_v<D>) { if (v) all.push_back(v); }
    else for (auto& e : v) gather(all, e);
}
template <class V>
void gather(TmsGb::Items& all, std::shared_ptr<V>& v) { if (v) all.push_back(v.get()); }
template <class V>
void gather(TmsGb::Items& all, const std::shared_ptr<V>& v) { if (v) all.push_back(v.get()); }

} // namespace detail

/**
 * Le gestionnaire d'un modèle : `Product::tms`, créé par `TM_MANAGER(Product)`.
 *
 *     Product::tms.save(p1, p2);
 *     Tlist<Product> cheap = Product::tms.filter([](auto& p) { return p.price < 500; });
 *     Tlist<Product> sorted = Product::tms.with(p).filter(p.city == "Douala").order(+p.name);
 *     Tms<Booking> Booking::tms = Tms<Booking>().check([](auto& b) { return b.end > b.start; });
 *
 * `with<Customer>(o, c)` rend le gestionnaire de deux modèles à la fois, dont les listes ont un objet de chacun par ligne.
 */
template <class... Ts>
class Tms : public TmsGb {
public:
    using T = std::tuple_element_t<0, std::tuple<Ts...>>;
    using List = Tlist<Ts...>;

private:
    /** [F] est un filtre : une lambda qui reçoit un objet et rend une condition. */
    template <class F>
    static constexpr bool asks() { return std::is_convertible_v<detail::AnswerOf<const std::decay_t<F>&, T&>, Tx>; }
    template <class... A>
    static constexpr bool chooses() {
        if constexpr (sizeof...(A) != 2) return false;
        else return asks<std::tuple_element_t<0, std::tuple<A...>>>();
    }

public:

    Tms() : Tms(std::shared_ptr<Tquery>()) {
        static const bool known = (TModelRegistry::add(&tmsCore<Ts>) && ...);
        (void)known;
    }
    explicit Tms(std::shared_ptr<Tquery> query) : TmsGb(CORES, sizeof...(Ts), std::move(query)) {}

    // ------------------------------------------------------------ ses règles
    /** Une règle qui parle de plusieurs champs : `check([](auto& b) { return b.end > b.start; })`. */
    template <class F>
    Tms& check(F rule) { return check("", std::move(rule)); }
    /** La même, avec un nom pour le message. */
    template <class F>
    Tms& check(const std::string& name, F rule) {
        TmsGb::check(name, [rule](void* item) -> Tx { return rule(*static_cast<T*>(static_cast<TBaseModel*>(item))); });
        return *this;
    }
    /** Des champs qui, pris ensemble, ne se répètent pas : `unique([](auto& e) { return e.name && e.city; })`. */
    template <class F>
    Tms& unique(F fields) {
        TmsGb::unique([fields] {
            T item;
            item.clazz();
            std::vector<std::string> names;
            const auto& group = fields(item);
            for (const BaseField* f : static_cast<const Tfields&>(group).parts()) names.push_back(f->name());
            return names;
        });
        return *this;
    }

    // ------------------------------------------------------------ lire
    List all() const { return Tms().filter(); }
    T get(std::int64_t key) const { return getByKey(key); }
    List get(const KeysType& keys) const { return getByKeys(keys); }
    /** L'objet qui a cette clé locale ; sinon un objet vide (`isNull()`). */
    T getByKey(std::int64_t key) const { T r; if (!fill(r, key)) r.null(true); return r; }
    T getById(std::int64_t id) const { T r; if (!fill(r, id, true)) r.null(true); return r; }
    List getByKeys(const KeysType& keys) const { return over("_id", keys); }
    List getByIds(const KeysType& ids) const { return over("id", ids); }
    /** Le premier enregistré, le deuxième, le dernier ; sinon un objet vide. */
    T first() const { return edge(true, 0); }
    T second() const { return edge(true, 1); }
    T last() const { return edge(false, 0); }
    /** Une liste à soi, de ce modèle. */
    List list(std::vector<typename List::ValueType> all) const { List r(_query); r.assign(std::make_move_iterator(all.begin()), std::make_move_iterator(all.end())); return r; }
    List empty() const { return List(_query); }

    // ------------------------------------------------------------ une requête
    /** Les variables dont parlent les conditions ; un modèle de plus par variable de plus. */
    template <class... More>
    Tms<Ts..., More...> with(Ts&... mine, More&... more) const { return Tms<Ts..., More...>(TmsGb::open({ static_cast<TBaseModel*>(&mine)..., static_cast<TBaseModel*>(&more)... })); }
    /** Ce que garde une fusion : `join(JoinType::LEFT)`. */
    Tms join(JoinType type) const { return set([&](Tquery& q) { q.join = type; }); }
    /** Ne rien lire avant `build()`. */
    Tms lazy(bool v = true) const { return set([&](Tquery& q) { q.lazy = v; }); }
    /** Faut-il suivre les liens des objets lus ? */
    Tms deepLinkResolve(bool v) const { return set([&](Tquery& q) { q.deepLink = v; }); }
    Tms disableDeepLink(bool v = true) const { return deepLinkResolve(!v); }

    List filter() const { return run(open()); }
    List filter(const Tx& tx) const { return then([&](Tquery& q) { where(q, tx); }); }
    List filter(T& item, const Tx& tx) const { return Tms(TmsGb::open({ &item })).filter(tx); }
    /** `Order::tms.filter([](auto& o) { return o.total > 100 && o.paid == true; })`. */
    template <class F, class = std::enable_if_t<std::is_convertible_v<detail::AnswerOf<const F&, Ts&...>, Tx>>>
    List filter(const F& ask) const { return apply(ask, [&](Tquery& q, const Tx& tx) { where(q, tx); }); }

    /** Met la table de la variable citée dans la requête : `Order::tms.with<Customer>(o, c).merge(o.customer == c)`. */
    List merge(const Tx& tx) const { return merged(JoinType::INNER, tx); }
    List mergeLeft(const Tx& tx) const { return merged(JoinType::LEFT, tx); }
    List mergeRight(const Tx& tx) const { return merged(JoinType::RIGHT, tx); }
    List mergeFull(const Tx& tx) const { return merged(JoinType::FULL, tx); }
    List mergeCross(const Tx& tx) const { return merged(JoinType::CROSS, tx); }
    List mergeSelf(const Tx& tx) const { return merged(JoinType::SELF, tx); }

    /**
     * La fusion automatique : plusieurs modèles lus en une seule requête, sans écrire leurs liens.
     *
     *     Order::tms.merge(Product::tms, Customer::tms, [](auto& s, auto& o, auto& p, auto& c) {
     *         s.order = -o._id; s.size = 25;
     *         return p.price > 100 && c.city == "Douala";            // le filtre
     *     });
     *
     * TModeler lit les `ModelField` de ces modèles et trouve par où ils se touchent, dans un sens (une commande et son produit) ou
     * dans l'autre (un client et ses commandes : une ligne par commande), pour les objets connus du serveur et pour ceux qui n'y
     * sont pas encore. Un modèle sans partenaire donne un objet vide (`isNull()`) et la ligne reste ; un filtre posé sur ce modèle la retire.
     * Avant les variables, le bloc peut demander les réglages `s` : `order`, `group`, `size`, `skip`, `on` ([StepSpec]).
     * Par étapes et page par page : `TFlowX(25).from(Order::tms).merge(Product::tms, …)`.
     */
    template <class B, class F = detail::Nothing>
    Tlist<T, B> merge(const Tms<B>& b, const F& ask = {}) const { return fused(ask, b); }
    template <class B, class C, class F = detail::Nothing>
    Tlist<T, B, C> merge(const Tms<B>& b, const Tms<C>& c, const F& ask = {}) const { return fused(ask, b, c); }
    template <class B, class C, class D, class F = detail::Nothing>
    Tlist<T, B, C, D> merge(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const F& ask = {}) const { return fused(ask, b, c, d); }
    template <class B, class C, class D, class E, class F = detail::Nothing>
    Tlist<T, B, C, D, E> merge(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const Tms<E>& e, const F& ask = {}) const { return fused(ask, b, c, d, e); }
    /** `order(+o.note, -o.total)` : par note, puis du plus grand total au plus petit. */
    template <class... More>
    List order(const Tx& tx, const More&... next) const { return then([&](Tquery& q) { sort(q, { tx, next... }); }); }
    List order(T& item, const Tx& tx) const { return Tms(TmsGb::open({ &item })).order(tx); }
    template <class F, class = std::enable_if_t<std::is_convertible_v<detail::AnswerOf<const F&, Ts&...>, Tx>>>
    List order(const F& ask) const { return apply(ask, [&](Tquery& q, const Tx& tx) { sort(q, { tx }); }); }
    template <class... Fields>
    List group(const Fields&... fields) const {
        return then([&](Tquery& q) {
            std::vector<const BaseField*> all;
            (gather(all, fields), ...);
            TmsGb::group(q, all);
        });
    }
    /** [size] lignes au plus, après en avoir passé [offset]. */
    List sub(int size, int offset = 0) const { return then([&](Tquery& q) { q.builder.limit(size).offset(offset); }); }
    List limit(int size) const { return sub(size); }

    /** Lit les lignes de la requête. */
    List build() const {
        const std::shared_ptr<Tquery> q = open();
        List all(q);
        read(*q, [&](TBaseModel** parts) { place(all, parts, std::index_sequence_for<Ts...>{}); });
        return all;
    }
    List ibuild() const { return run(open()); }

    // ------------------------------------------------------------ calculer, sans charger les objets
    /**
     * Un calcul fait par la base : `sum`, `avg`, `min`, `max`, `count`, `countDistinct`.
     *
     *     Order::tms.calc([](auto& o) { return o.total.sum(); }).value();                      // toutes les commandes
     *     Order::tms.calc([](auto& s, auto& o) {                                               // les 3 meilleurs clients
     *         s.filter = o.paid == true; s.group = o.customer; s.order = -o.total.sum(); s.size = 3;
     *         return o.total.sum();
     *     });
     *     Order::tms.calc(Customer::tms, [](auto& s, auto& o, auto& c) { s.group = c.city; return o.total.sum(); });    // sur une fusion, comme [merge]
     *
     * Une somme, une moyenne, un plus petit ou un plus grand de rien est absent ; un compte de rien vaut 0.
     * Sur une fusion, chaque ligne de la fusion compte : un client y est autant de fois qu'il a de commandes.
     */
    template <class F>
    auto calc(const F& ask) const { return computed(ask); }
    template <class B, class F>
    auto calc(const Tms<B>& b, const F& ask) const { return computed(ask, b); }
    template <class B, class C, class F>
    auto calc(const Tms<B>& b, const Tms<C>& c, const F& ask) const { return computed(ask, b, c); }
    template <class B, class C, class D, class F>
    auto calc(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const F& ask) const { return computed(ask, b, c, d); }
    template <class B, class C, class D, class E, class F>
    auto calc(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const Tms<E>& e, const F& ask) const { return computed(ask, b, c, d, e); }
    /**
     * Le nombre de lignes, compté par la base : `Order::tms.count([](auto& o) { return o.total > 40.0; })` ; sans filtre, toutes.
     * Sur une fusion, le nombre de lignes que rendrait [merge]. Un compte par groupe : `calc([](auto& s, auto& o) { s.group = o.customer; return o._id.count(); })`.
     */
    template <class F = detail::Nothing>
    std::int64_t count(const F& ask = {}) const { return counted(ask); }
    template <class B, class F = detail::Nothing>
    std::int64_t count(const Tms<B>& b, const F& ask = {}) const { return counted(ask, b); }
    template <class B, class C, class F = detail::Nothing>
    std::int64_t count(const Tms<B>& b, const Tms<C>& c, const F& ask = {}) const { return counted(ask, b, c); }
    template <class B, class C, class D, class F = detail::Nothing>
    std::int64_t count(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const F& ask = {}) const { return counted(ask, b, c, d); }
    template <class B, class C, class D, class E, class F = detail::Nothing>
    std::int64_t count(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const Tms<E>& e, const F& ask = {}) const { return counted(ask, b, c, d, e); }
    /**
     * Les valeurs d'un champ, chacune une seule fois, triées et sans les absentes : `Customer::tms.distinct([](auto& c) { return c.city; })`.
     * Pour un lien, les objets eux-mêmes : `Order::tms.distinct([](auto& o) { return o.customer; })` = les clients qui ont commandé.
     * `filter`, `order`, `size`, `skip`, `on` : comme [calc].
     */
    template <class F>
    auto distinct(const F& ask) const { return differing(ask); }
    template <class B, class F>
    auto distinct(const Tms<B>& b, const F& ask) const { return differing(ask, b); }
    template <class B, class C, class F>
    auto distinct(const Tms<B>& b, const Tms<C>& c, const F& ask) const { return differing(ask, b, c); }
    template <class B, class C, class D, class F>
    auto distinct(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const F& ask) const { return differing(ask, b, c, d); }
    template <class B, class C, class D, class E, class F>
    auto distinct(const Tms<B>& b, const Tms<C>& c, const Tms<D>& d, const Tms<E>& e, const F& ask) const { return differing(ask, b, c, d, e); }

    // ------------------------------------------------------------ enregistrer
    /** Crée ou modifie ces objets, avec leur état et leurs liens. Rend le nombre d'objets écrits : 0, c'est refusé. */
    template <class First, class... More>
    int save(First&& first, More&&... more) const {
        if constexpr (std::is_same_v<std::decay_t<First>, bool>) return keep(first, these(more...));
        else return keep(false, these(first, more...));
    }
    /** Les enregistre, puis les envoie au serveur : [onServed] reçoit ce qu'il a rendu. */
    template <class L, class F, class = std::enable_if_t<std::is_invocable_v<F&, const Tlist<T>*>>>
    int save(L&& items, F&& onServed) const { return keep(false, these(items), typed(std::forward<F>(onServed))); }
    /** Les lignes seulement, sans état ni liens. */
    template <class... A>
    int create(A&&... items) const { return createRows(these(items...)); }
    template <class... A, class = std::enable_if_t<!chooses<A...>()>>
    int update(A&&... items) const { return updateRows(these(items...)); }
    /** Change tous les objets que [filter] choisit : `update([](auto& p) { return p.city == "Douala"; }, [](auto& p) { p.open = true; })`. */
    template <class F, class G, class = std::enable_if_t<chooses<F, G>()>, class = void>
    int update(const F& filter, const G& change) const {
        return written([&] {
            List all = chosen(filter);
            for (auto& item : all) change(item);
            return save(all);
        });
    }
    /** Supprime ces objets, et ce qui en dépend. Rend le nombre d'objets supprimés. */
    template <class First, class... More, class = std::enable_if_t<!asks<First>()>>
    int del(First&& first, More&&... more) const {
        if constexpr (std::is_same_v<std::decay_t<First>, bool>) return remove(first, these(more...));
        else return remove(false, these(first, more...));
    }
    /** Supprime tous les objets que [filter] choisit. */
    template <class F, class = std::enable_if_t<asks<F>()>, class = void>
    int del(const F& filter, bool fromServer = false) const {
        return written([&] {
            List all = chosen(filter);
            return remove(fromServer, these(all));
        });
    }
    template <class... A>
    int simulate(A&&... items) const { return TmsGb::simulate(these(items...)); }
    /** Annonce que ces objets ont changé, sans les enregistrer. */
    template <class... A>
    int publish(A&&... items) const { return TmsGb::publish(these(items...)); }
#ifndef emit                                                // Qt en fait un mot à lui : y écrire `publish`
    template <class... A>
    int emit(A&&... items) const { return publish(items...); }
#endif
    /** Vide la table, la recrée comme le modèle la décrit aujourd'hui, et y remet ses lignes. */
    bool migrate() const {
        std::vector<T> backup = Tms<T>().all();
        if (!clear()) return false;
        create(backup);
        return true;
    }

    // ------------------------------------------------------------ avec le serveur
    template <class L>
    void serve(L&& items, ResultItemsCallback<T> result = nullptr) const { TmsGb::serve(these(items), typed(std::move(result))); }
    /** Demande ces objets au serveur ; rend ceux de l'appareil en attendant. */
    template <class L>
    List refresh(const L& items, ResultItemsCallback<T> result = nullptr) const {
        const KeysType keys = List(items).keys();
        TmsGb::serveRefresh(keys, nullptr, typed(std::move(result)));
        return getByKeys(keys);
    }
    /** Demande au serveur ce que dit cette requête, ou seulement ce qui a changé ([pull]) ; sans requête, tout. */
    void ask(bool pull, ResultItemsCallback<T> result) const { TmsGb::serveRefresh({}, std::make_shared<RequestConfigBase>(pull), typed(std::move(result))); }
    /** Y supprime ces objets ; sans clé, tout ce que dit cette requête. */
    void askDelete(const KeysType& keys, ResultItemsCallback<T> result) const { TmsGb::serveDelete(keys, typed(std::move(result))); }
    /** Demande tout au serveur, ou y supprime tout. */
    void all(ResultItemsCallback<T> result) const { Tms().ask(false, std::move(result)); }
    void clear(ResultItemsCallback<T> result) const { Tms().askDelete({}, std::move(result)); }
    using TmsGb::clear;

    /** La réponse du serveur ira dans ce flux ([Tlist::asFlow]) ; la demande est faite par cette fonctionnalité ([Tlist::asFeature]). */
    List asFlow(const TFlow<T>& flow) const { return List(open()).asFlow(flow); }
    List collectAsFlow(const TFlow<T>& flow) const { return asFlow(flow); }
    List asFeature(const std::shared_ptr<TFeatureGb>& feature) const { return List(open()).asFeature(feature); }
    List executeAsFeature(const std::shared_ptr<TFeatureGb>& feature) const { return asFeature(feature); }

private:
    template <class...>
    friend class Tms;

    // ------------------------------------------------------------ une demande sur plusieurs modèles : le bloc parle de variables neuves
    template <class... More>
    std::vector<TmergeStep> steps(const Tms<More>&... more) const {
        static_assert(sizeof...(Ts) == 1, "TModeler : une fusion part d'un seul modele, `Order::tms.merge(Product::tms, …)`");
        return { TmergeStep(*this), TmergeStep(more)... };
    }
    template <class M>
    static M& variable(TmergeStep& s) { return static_cast<M&>(*s.item); }
    template <class... More, class F, class S, std::size_t... Is>
    static decltype(auto) told(const F& ask, S& spec, std::vector<TmergeStep>& all, std::index_sequence<Is...>) { return detail::tell(ask, spec, variable<T>(all[0]), variable<More>(all[Is + 1])...); }
    template <class... More, class F, std::size_t... Is>
    static void choose(const F& ask, std::vector<TmergeStep>& all, std::index_sequence<Is...>) { all[0].filter = detail::filterOf(ask, all[0].spec, variable<T>(all[0]), variable<More>(all[Is + 1])...); }

    template <class F, class... More>
    Tlist<T, More...> fused(const F& ask, const Tms<More>&... more) const {
        std::vector<TmergeStep> all = steps(more...);
        choose<More...>(ask, all, std::index_sequence_for<More...>{});
        const int size = all[0].spec.size, skip = all[0].spec.skip;
        Tmerge merge(std::move(all));
        Tlist<T, More...> r(merge.query());
        merge.rows(size, skip, [&](TBaseModel** parts) { Tms<T, More...>::place(r, parts, std::index_sequence_for<T, More...>{}); });
        return r;
    }
    template <class F, class... More>
    static std::int64_t counting(const F& ask, std::vector<TmergeStep> all) {
        choose<More...>(ask, all, std::index_sequence_for<More...>{});
        return detail::counted(std::move(all));
    }
    template <class F, class... More>
    std::int64_t counted(const F& ask, const Tms<More>&... more) const { return counting<F, More...>(ask, steps(more...)); }
    template <class F, class... More>
    auto computed(const F& ask, const Tms<More>&... more) const {
        std::vector<TmergeStep> all = steps(more...);
        CalcSpec spec;
        Treleve releve;
        const auto field = told<More...>(ask, spec, all, std::index_sequence_for<More...>{});
        releve.stop();
        using Field = std::decay_t<decltype(field)>;
        static_assert(std::is_base_of_v<BaseField, Field>, "TModeler : calc attend un calcul, comme o.total.sum()");
        std::vector<typename Tcalc<typename Field::Value>::Row> rows;
        for (detail::CalcRow& row : detail::calculated(std::move(all), spec, field, origin(releve, field))) {
            auto value = detail::valueIn(field, row.value);
            rows.push_back({ std::move(value), std::move(row) });
        }
        return Tcalc<typename Field::Value>(std::move(rows));
    }
    template <class F, class... More>
    auto differing(const F& ask, const Tms<More>&... more) const {
        std::vector<TmergeStep> all = steps(more...);
        CalcSpec spec;
        Treleve releve;
        const auto field = told<More...>(ask, spec, all, std::index_sequence_for<More...>{});
        releve.stop();
        using Field = std::decay_t<decltype(field)>;
        static_assert(std::is_base_of_v<BaseField, Field>, "TModeler : distinct attend un champ, comme c.city");
        using V = typename Field::Value;
        std::conditional_t<detail::isModel<V>, Tlist<V>, std::vector<V>> r;
        for (detail::CalcRow& row : detail::differing(std::move(all), spec, field, origin(releve, field))) {
            if constexpr (detail::isModel<V>) { if (row.item) r.push_back(static_cast<const V&>(*row.item)); }
            else if (auto v = detail::valueIn(field, row.group)) r.push_back(std::move(*v));
        }
        return r;
    }
    static const BaseField* origin(const Treleve& releve, const BaseField& field) { return static_cast<const BaseField*>(releve.origin(&field)); }

    template <class... A>
    static Items these(A&... items) {
        Items all;
        (detail::gather(all, items), ...);
        return all;
    }
    static void gather(std::vector<const BaseField*>& all, const Tfields& f) { for (const BaseField* one : f.parts()) all.push_back(one); }

    template <std::size_t... Is>
    static void place(List& all, TBaseModel** parts, std::index_sequence<Is...>) {
        all.emplace_back();
        if constexpr (List::ALONE) parts[0] = &all.back();
        else ((parts[Is] = &std::get<Is>(all.back())), ...);
    }

    List run(const std::shared_ptr<Tquery>& q) const { return q->lazy ? List(q) : Tms(q).build(); }
    template <class F>
    List then(F&& f) const {
        const std::shared_ptr<Tquery> q = open();
        f(*q);
        return run(q);
    }
    /** La même chose sur les variables de la requête, ou sur des variables neuves si elle n'en a pas. */
    template <class F, class G>
    List apply(const F& ask, G&& use) const {
        const std::shared_ptr<Tquery> q = openOwned();
        use(*q, asking(*q, ask, std::index_sequence_for<Ts...>{}));
        return run(q);
    }
    template <class F, std::size_t... Is>
    static Tx asking(const Tquery& q, const F& ask, std::index_sequence<Is...>) { return ask(static_cast<Ts&>(*q.items[Is])...); }
    template <class F>
    Tms set(F&& f) const {
        Tms r(open());
        f(*r._query);
        return r;
    }
    List merged(JoinType type, const Tx& tx) const { return then([&](Tquery& q) { q.join = type; merging(q, tx); }); }

    List over(const char* column, const KeysType& keys) const {
        const Tms one(Tms().openOwned());
        return one.filter(Tx(one._query->items[0]->field(column), Top::In, std::vector<Tany>(keys.begin(), keys.end())));
    }
    T edge(bool start, int skip) const {
        T r;
        if (!TmsGb::edge(r, start, skip)) r.null(true);
        return r;
    }
    /** Les objets d'un `update` ou d'un `del` par filtre : leurs liens ne sont pas suivis. */
    template <class F>
    List chosen(const F& filter) const {
        const std::shared_ptr<Tquery> q = Tms<T>().openOwned();
        q->deepLink = false;
        const Tx tx = filter(static_cast<T&>(*q->items[0]));
        if (tx.isAggr()) throw std::invalid_argument(modelClass()->name() + " : un calcul ne choisit pas des lignes");
        where(*q, tx);
        return Tms(q).build();
    }
    template <class F>
    static int written(F&& block) {
        try { return TdbAtomic::once(block); }
        catch (const TdbRefused& e) { return TdbAtomic::refused(e); }
    }
    static ServedItems typed(ResultItemsCallback<T> result) {
        if (!result) return nullptr;
        return [result](const std::vector<std::shared_ptr<TBaseModel>>* items) {
            if (!items) { result(nullptr); return; }
            Tlist<T> all;
            for (const auto& v : *items) all.push_back(static_cast<const T&>(*v));
            result(&all);
        };
    }

    static constexpr CoreOf CORES[] = { &tmsCore<Ts>... };
};

/** Plusieurs écritures en une seule, tout ou rien : `atomic([&] { stock.save(); order.save(); })`. Faux si l'une est refusée. */
template <class F>
bool atomic(F&& block) {
    try { TdbAtomic::once([&] { block(); }); return true; }
    catch (const TdbRefused& e) { TdbAtomic::refused(e); return false; }
}

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms {
    using ::ai::tambo::tmodeler::Tms;
}
