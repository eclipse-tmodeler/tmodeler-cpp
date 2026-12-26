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
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../ms/Tms.h"
#include "StateFlow.h"
#include "StepSpec.h"

namespace ai::tambo::tmodeler {

/**
 * `TFlowX` : charge à la demande des ensembles d'objets de MODÈLES DIFFÉRENTS, `size` lignes à la fois.
 *
 * Là où [TFlow] charge une liste d'un seul modèle, `TFlowX` enchaîne des étapes :
 *   o1 = `from(Modèle1, filtre)` → o2 = `then<Modèle1>(Modèle2, (m2, o1) → filtre)` → o3 = `then<Modèle2>(Modèle3, (m3, o2) → filtre)` …
 * Chaque étape est un filtre TModeler nourri par l'objet de l'étape précédente.
 *
 * `merge` ajoute un modèle lié à la même requête, sans écrire le lien : la plus rapide des écritures, et la seule où un filtre
 * sur le modèle ajouté choisit les lignes (« les 25 dernières commandes dont le produit coûte plus de 100 ») :
 *
 *     TFlowX flow(25);
 *     flow.from(Order::tms, [](auto& s, auto& o) { s.order = -o._id; }).merge(Product::tms, [](auto& p) { return p.price > 100; }).merge(Customer::tms);
 *     flow.load([](const TFlowX::Row& row) { std::cout << row.at<Order>(0).ref.get() << " " << row.at<Customer>(2).name.get() << "\n"; });
 *
 * Chaque bloc rend le filtre de son étape ; s'il en a besoin, il reçoit avant ses variables les réglages `s` ([StepSpec]) :
 * `order`, `group`, `skip`. [load] donne des [Row] : une ligne est prête, elle est livrée, puis la suivante est préparée : une
 * requête à la fois. Ce qui est chargé reste dans [rows] ; [recycle] le libère, et [reset] repart de zéro.
 * Copié, c'est le même flux ; un chargement en cours va à son terme même si le `TFlowX` n'existe plus.
 */
class TFlowX {
public:
    using StepSpec = ::ai::tambo::tmodeler::StepSpec;
    using Items = std::vector<std::shared_ptr<TBaseModel>>;

    /** Une ligne chargée : un objet par étape, vide (`isNull()`) si l'étape n'a rien trouvé. Copiée, ses objets sont les mêmes. */
    class Row {
    public:
        explicit Row(Items items) : _items(std::make_shared<const Items>(std::move(items))) {}

        /** L'objet de cette étape ; 0 = l'étape de départ. */
        template <class T>
        T& at(std::size_t step) const {
            if (auto* v = dynamic_cast<T*>(&(*this)[step])) return *v;
            wrong(step, Treflector::of<T>());
        }
        TBaseModel& operator[](std::size_t step) const { return *_items->at(step); }
        /** Celui de l'étape de départ. */
        TBaseModel& root() const { return *_items->front(); }
        template <class T>
        T& root() const { return at<T>(0); }
        std::size_t size() const { return _items->size(); }
        const Items& items() const { return *_items; }

    private:
        [[noreturn]] void wrong(std::size_t step, const Tclass& asked) const;
        std::shared_ptr<const Items> _items;
    };

    using OnRow = std::function<void(const Row& row)>;
    using OnLoaded = std::function<void(const std::vector<Row>& rows)>;
    using OnError = std::function<void(const std::exception& e)>;

    /** [size] : le nombre de lignes de chaque [load]. */
    explicit TFlowX(int size = 1);

    /** Étape 1 : le modèle de départ, son filtre et son ordre (par défaut `_id` croissant, comme [TFlow]). */
    template <class T, class F = detail::Nothing, class = std::enable_if_t<!std::is_same_v<F, bool>>>
    TFlowX& from(const Tms<T>& tms, const F& ask = {}) { return from(tms, false, ask); }
    template <class T, class F = detail::Nothing>
    TFlowX& from(const Tms<T>& tms, bool resolveLinks, const F& ask = {}) { return begin(tms, resolveLinks, alone<T>(ask)); }
    /**
     * Étape suivante : un autre modèle, filtré à partir de l'objet de l'étape précédente ([P] est son type) :
     * `then<Order>(Bill::tms, [](auto& b, auto& o) { return b.order == o; })`. Un seul objet est pris, par défaut le plus récent.
     */
    template <class P, class T, class F>
    TFlowX& then(const Tms<T>& tms, const F& ask) { return then<P>(tms, false, ask); }
    template <class P, class T, class F>
    TFlowX& then(const Tms<T>& tms, bool resolveLinks, const F& ask) {
        return follow(tms, resolveLinks, [ask](StepSpec& s, TBaseModel& item, TBaseModel* before) { return detail::filterOf(ask, s, static_cast<T&>(item), static_cast<P&>(*before)); }, Treflector::of<P>());
    }
    /**
     * Étape suivante : un modèle lié à l'un de ceux d'avant, lu dans la même requête que l'étape `from` ou `then` qui précède.
     * TModeler trouve le lien : ne pas l'écrire. Sans partenaire, l'objet est vide et la ligne reste ; un filtre posé ici la retire.
     * Un client et ses commandes : une ligne par commande, et `size` compte les lignes.
     */
    template <class T, class F = detail::Nothing, class = std::enable_if_t<!std::is_same_v<F, bool>>>
    TFlowX& merge(const Tms<T>& tms, const F& ask = {}) { return merge(tms, false, ask); }
    template <class T, class F = detail::Nothing>
    TFlowX& merge(const Tms<T>& tms, bool resolveLinks, const F& ask = {}) { return add(tms, resolveLinks, alone<T>(ask)); }

    /**
     * Charge les `size` lignes suivantes : [onRow] reçoit chacune dès qu'elle est prête, [onLoaded] toutes celles de ce chargement
     * à la fin, [onError] ce qui a échoué. Sans effet si un chargement est déjà en cours, ou si tout est chargé.
     * Un [cancel] ou un [reset] pendant le chargement arrête la livraison des lignes suivantes.
     */
    void load(OnRow onRow = nullptr, OnLoaded onLoaded = nullptr, OnError onError = nullptr);
    /** Arrête le chargement en cours : la requête déjà partie finit, mais plus rien n'est livré. */
    void cancel();
    /**
     * Retire les lignes dont l'objet de départ a cette clé (offre refusée, expirée…). Le curseur recule d'autant : la source
     * filtrée a perdu cet objet, le suivant prend sa place.
     */
    void remove(std::int64_t rootId);
    /**
     * Remplace, à la même place, les lignes d'un objet de départ déjà chargé, quand il a changé. Sans effet s'il n'est pas chargé.
     * Avec `merge`, il peut avoir maintenant plus ou moins de lignes, ou aucune : [onRow] reçoit chacune.
     */
    template <class T>
    void replace(const T& root, OnRow onRow = nullptr) { replace(std::static_pointer_cast<TBaseModel>(std::make_shared<T>(root)), std::move(onRow)); }
    /** Ajoute en tête la ligne d'un objet reçu directement (notification) ; elle remplace celle du même objet. Le curseur ne bouge pas. */
    template <class T>
    void prepend(const T& root, OnRow onRow = nullptr) { prepend(std::static_pointer_cast<TBaseModel>(std::make_shared<T>(root)), std::move(onRow)); }
    void replace(std::shared_ptr<TBaseModel> root, OnRow onRow);
    void prepend(std::shared_ptr<TBaseModel> root, OnRow onRow);
    /** Libère la mémoire : ne garde que les [keep] premières lignes ; le prochain [load] reprend après elles. */
    void recycle(int keep = 0);
    /** Repart de zéro. */
    void reset();

    /** Tout ce qui est chargé et gardé, dans l'ordre de chargement. */
    StateFlow<std::vector<Row>> rows;
    StateFlow<bool> isLoading, isComplete;
    /** Ce qui a échoué au dernier chargement ; vide si tout va bien. */
    StateFlow<std::string> error;

private:
    struct Core;
    /** Le bloc d'une étape, avec l'objet de l'étape d'avant pour `then`. */
    using Ask = std::function<Tx(StepSpec& s, TBaseModel& item, TBaseModel* before)>;

    explicit TFlowX(std::shared_ptr<Core> core);
    template <class T, class F>
    static Ask alone(const F& ask) { return [ask](StepSpec& s, TBaseModel& item, TBaseModel*) { return detail::filterOf(ask, s, static_cast<T&>(item)); }; }
    TFlowX& begin(const TmsGb& tms, bool resolveLinks, Ask ask);
    TFlowX& follow(const TmsGb& tms, bool resolveLinks, Ask ask, const Tclass& before);
    TFlowX& add(const TmsGb& tms, bool resolveLinks, Ask ask);

    std::shared_ptr<Core> _core;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::MutableStateFlow;
    using ::ai::tambo::tmodeler::StateFlow;
    using ::ai::tambo::tmodeler::TFlowX;
}
