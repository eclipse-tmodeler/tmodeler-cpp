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
#include <type_traits>
#include <utility>
#include <vector>
#include "../ms/Tms.h"
#include "../ms/observer/Twatch.h"
#include "TBaseModel.h"

namespace ai::tambo::tmodeler {

/** Ce qu'un modèle sait faire de plus quand on connaît son type : `TModel<Product>` et `TModel0<Tstate>` en dérivent. */
template <class T, class Base>
class TModelOf : public Base {
    template <class F>
    static constexpr bool CHANGES = std::is_invocable_v<F&, T&>;
    template <class F>
    static constexpr bool READS = std::is_invocable_v<F&, const BaseField&, const Tany&>;
    template <class F>
    static constexpr bool ANSWERS = std::is_invocable_v<F&, const T*> && !CHANGES<F>;

public:
    using Base::onDelete;
    using Base::onUpdate;
    using Base::save;

    // ------------------------------------------------------------ enregistrer
    /** Change l'objet, puis l'enregistre : `p.save([](auto& p) { p.price = 500; })`. */
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    T& save(F&& block) { block(me()); this->save(); return me(); }
    /** L'enregistre, puis l'envoie au serveur : [onServed] reçoit l'objet que le serveur a rendu ; `nullptr` si l'envoi a échoué. */
    template <class F, std::enable_if_t<ANSWERS<F>, int> = 0>
    int save(F&& onServed) { return gb().keep(false, { this }, one(std::forward<F>(onServed))); }
    template <class S, class F, std::enable_if_t<ANSWERS<S> && CHANGES<F>, int> = 0>
    T& save(S&& onServed, F&& block) { block(me()); gb().keep(false, { this }, one(std::forward<S>(onServed))); return me(); }
    /** Change l'objet, l'enregistre, et prévient ceux qui l'attendent. */
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    T& notify(F&& block) { return save(std::forward<F>(block)); }
    /** Change l'objet et prévient ceux qui l'attendent, sans l'enregistrer. */
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    T& publish(F&& block) { block(me()); gb().publish({ this }); return me(); }
#ifndef emit                                                // Qt en fait un mot à lui : y écrire `publish`
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    T& emit(F&& block) { return publish(std::forward<F>(block)); }
#endif

    // ------------------------------------------------------------ être prévenu
    /**
     * Quand cet objet est enregistré, ou annoncé sans l'être (`emit`) :
     *
     *     p.onChange([](Product& now) { … });                                 // l'objet à jour
     *     p.onChange(p.price, [](double v) { … });                            // quand ce champ change
     *     p.onChange([](const BaseField& f, const Tany& v) { … });            // pour chaque champ qui change
     *
     * Rend l'abonnement ; `Product::tms.removeObserver(…)` l'arrête.
     */
    template <class F, std::enable_if_t<CHANGES<F> || READS<F>, int> = 0>
    std::shared_ptr<TModelObserver> onChange(F c) { return watch(Twatch::CHANGE | Twatch::EMIT, std::move(c)); }
    template <class D, class F, std::enable_if_t<std::is_base_of_v<BaseField, D>, int> = 0>
    std::shared_ptr<TModelObserver> onChange(const D& field, F c) { return watch(Twatch::CHANGE | Twatch::EMIT, field, std::move(c)); }
    /** Seulement quand il est enregistré. */
    template <class F, std::enable_if_t<CHANGES<F> || READS<F>, int> = 0>
    std::shared_ptr<TModelObserver> onCommitted(F c) { return watch(Twatch::CHANGE, std::move(c)); }
    template <class D, class F, std::enable_if_t<std::is_base_of_v<BaseField, D>, int> = 0>
    std::shared_ptr<TModelObserver> onCommitted(const D& field, F c) { return watch(Twatch::CHANGE, field, std::move(c)); }
    /** Seulement quand il est annoncé sans être enregistré. */
    template <class F, std::enable_if_t<CHANGES<F> || READS<F>, int> = 0>
    std::shared_ptr<TModelObserver> onEmit(F c) { return watch(Twatch::EMIT, std::move(c)); }
    template <class D, class F, std::enable_if_t<std::is_base_of_v<BaseField, D>, int> = 0>
    std::shared_ptr<TModelObserver> onEmit(const D& field, F c) { return watch(Twatch::EMIT, field, std::move(c)); }
    /** Quand il est modifié ; quand il est supprimé. */
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    std::shared_ptr<TModelObserver> onUpdate(F c) { return watch(Twatch::UPDATE, std::move(c)); }
    template <class F, std::enable_if_t<CHANGES<F>, int> = 0>
    std::shared_ptr<TModelObserver> onDelete(F c) { return watch(Twatch::DELETED, std::move(c)); }

    // ------------------------------------------------------------ dans une requête
    /** Cette variable de la requête est cet objet-là : `Order::tms.with(o).filter(o.eq(order))`. */
    Tx eq(const T& v) const { return only(v, Top::Equal); }
    Tx ne(const T& v) const { return only(v, Top::NotEqual); }
    /** Elle est l'un de ceux-là. */
    Tx into(const std::vector<T>& all) const {
        std::vector<Tany> served, local;
        for (const T& v : all) {
            if (v.isServed()) served.push_back(v.id.getValue());
            else if (v.isSaved()) local.push_back(v._id.getValue());
        }
        const auto in = [](const IntField& f, std::vector<Tany> keys) { return Tx(&f, Top::In, std::move(keys)); };
        if (local.empty()) return in(this->id, std::move(served));
        if (served.empty()) return in(this->_id, std::move(local));
        return in(this->id, std::move(served)) || in(this->_id, std::move(local));
    }
    Tx outOf(const std::vector<T>& all) const { return !into(all); }

    // ------------------------------------------------------------ avec le serveur
    /** Le redemande au serveur ; [result] reçoit l'objet à jour, `nullptr` si l'envoi a échoué. */
    void operator()(std::function<void(const T*)> result) { gb().serveRefresh({ this->_id.get() }, nullptr, one(std::move(result))); }
    /** L'objet tel qu'il est maintenant dans la base ; avec [result], le redemande aussi au serveur. */
    T refresh(std::function<void(const T*)> result = nullptr) {
        if (result) (*this)(std::move(result));
        T now;
        return this->isCreated() && gb().fill(now, this->_id.get()) ? now : me();
    }
    /** L'envoie au serveur, s'il n'y est pas encore ou s'il a changé. */
    T& serve(std::function<void(const T*)> result = nullptr) { gb().serve({ this }, one(std::move(result))); return me(); }
    T& serveCreate(std::function<void(const T*)> result = nullptr) { gb().serveCreate({ this->_id.get() }, one(std::move(result))); return me(); }
    T& serveUpdate(std::function<void(const T*)> result = nullptr) { gb().serveUpdate({ this->_id.get() }, one(std::move(result))); return me(); }

protected:
    T& me() { return static_cast<T&>(*this); }
    const T& me() const { return static_cast<const T&>(*this); }
    /** Son gestionnaire, sans le type de ses objets. */
    static const TmsGb& gb() { return T::tms; }
    /** Le premier objet d'une réponse du serveur. */
    static ServedItems one(std::function<void(const T*)> result) {
        if (!result) return nullptr;
        return [result](const std::vector<std::shared_ptr<TBaseModel>>* items) { result(items && !items->empty() ? static_cast<const T*>(items->front().get()) : nullptr); };
    }

private:
    Tx only(const T& v, Top op) const { return v.isServed() ? Tx(&this->id, op, v.id.getValue()) : Tx(&this->_id, op, v._id.getValue()); }
    template <class F>
    std::shared_ptr<TModelObserver> watch(int kinds, F c) {
        if constexpr (CHANGES<F>) return Twatch::start(me(), std::make_shared<T>(me()), kinds, [c](TBaseModel& now) mutable { c(static_cast<T&>(now)); });
        else return Twatch::fields(me(), std::make_shared<T>(me()), kinds, "", [c](const BaseField& f) mutable { c(f, f.getValue()); });
    }
    template <class D, class F>
    std::shared_ptr<TModelObserver> watch(int kinds, const D& field, F c) {
        this->clazz();
        return Twatch::fields(me(), std::make_shared<T>(me()), kinds, field.name(), [c](const BaseField& f) mutable { c(static_cast<const D&>(f).get()); });
    }
};

/** Un modèle sans état ni liens notés : il reste sur l'appareil. Presque tous les modèles dérivent plutôt de `TModel`. */
template <class T>
class TModel0 : public TModelOf<T, TBaseModel> {};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TModel0;
}
