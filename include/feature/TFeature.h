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

#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "../ms/Tms.h"
#include "../scheduler/TFlow.h"
#include "TFeatureGb.h"

namespace ai::tambo::tmodeler {

/**
 * Une fonctionnalité : une action de l'application qui part au serveur et en revient en une seule demande, avec tous les modèles
 * qu'elle touche. Le serveur a la même, sous la même adresse.
 *
 *     class CreateMessageFeature : public TFeature<Message> {
 *     public:
 *         explicit CreateMessageFeature(const Message& m) { inject(m); }
 *         Optimization optimization() const override { return Optimization::HIGH; }
 *         std::shared_ptr<TServerConfigBase> onSync() const override { return app.sync(TFeature::onSync(), "messages/create/"); }
 *     };
 *     std::make_shared<CreateMessageFeature>(m)->push([](TFlow<Message>* flow) { if (flow) flow->load(…); });
 *
 * Elle se crée par `std::make_shared` : la demande continue même si personne ne la garde. Sans moteur de synchronisation (TBridge),
 * rien ne part : la réponse n'arrive jamais.
 */
template <class T>
class TFeature : public TFeatureGb {
public:
    /** Reçoit le flux des objets rendus, sur le fil de l'écran ; `nullptr` si la demande n'a pas pu partir. Un échec en chemin s'annonce à [observer]. */
    using Result = ResultItemFlowCallback<T>;

    /** Les objets du dernier envoi. */
    Tlist<T> items;
    Tms<T> tms() const { return Tms<T>(); }
    /** Le modèle de [T] ; à réécrire quand elle en envoie ou en reçoit plusieurs. */
    std::vector<TmsGb> modelsMain() const override { return { Tms<T>() }; }

    // ------------------------------------------------------------ la demande
    /** Envoie ces objets, ou seulement ce que la fonctionnalité porte déjà (`inject`). */
    virtual void push(const Tlist<T>& items, Result result) {
        begin([this, items](Result done) { doPush(items, std::move(done)); }, std::move(result));
    }
    void push(Result result) { push(Tlist<T>(), std::move(result)); }
    /** Demande ce qui a changé depuis la dernière fois ; [query] : pour cette requête, préparée par `lazy()`. */
    virtual void pull(const std::optional<Tlist<T>>& query, Result result) {
        begin([this, query](Result done) { doPull(query, std::move(done)); }, std::move(result));
    }
    void pull(Result result) { pull(std::nullopt, std::move(result)); }
    /** Demande tout ce que dit [query]. */
    virtual void build(const std::optional<Tlist<T>>& query, Result result) {
        begin([this, query](Result done) { doBuild(query, std::move(done)); }, std::move(result));
    }
    void build(Result result) { build(std::nullopt, std::move(result)); }

    /** Les mêmes, sans attendre une place du réseau, et sans revenir sur le fil de l'écran. */
    virtual void doPush(const Tlist<T>& items, Result result) {
        this->items = items;
        Objects all;
        for (const T& one : items) all.push_back(std::make_shared<T>(one));
        TFlow<T> flow = newFlow();
        TFeatureGb::push(all, flow.gb(), told(flow, std::move(result)));
    }
    virtual void doPull(const std::optional<Tlist<T>>& query, Result result) { doAsk(true, query, std::move(result)); }
    virtual void doBuild(const std::optional<Tlist<T>>& query, Result result) { doAsk(false, query, std::move(result)); }

    // ------------------------------------------------------------ ce qui revient
    /** Les objets que le serveur a rendus pour ce modèle : `f->flow(User::tms).load(…)`. */
    template <class K>
    TFlow<K> flow(const Tms<K>& model) {
        if (const auto mine = flowOf(model)) return TFlow<K>::of(mine);
        TFlow<K> flow(Tms<K>(), TFlow<K>::Mode::MANUAL);
        keep(model, flow.gb());
        return flow;
    }

protected:
    // ------------------------------------------------------------ ce qui part avec la demande
    using TFeatureGb::inject;
    /** Un objet, dans le paramètre `t_meta`. */
    template <class K, std::enable_if_t<std::is_base_of_v<TBaseModel, K>, int> = 0>
    void inject(const K& value) { param(metaDataLabel, value.data()); }
    /** Un paramètre : un objet (en JSON), un texte ou un nombre. */
    template <class V>
    void inject(const std::string& label, const V& value) {
        if constexpr (std::is_base_of_v<TBaseModel, V>) param(label, value.data());
        else if constexpr (std::is_same_v<V, bool>) param(label, value ? "true" : "false");
        else param(label, cellText(cell(value)));
    }
    /** Ces objets partent avec la demande. */
    template <class K>
    void inject(const Tlist<K>& items) {
        Objects all;
        for (const K& one : items) all.push_back(std::make_shared<K>(one));
        TFeatureGb::inject(all);
    }
    /** Une requête sur un autre modèle : `inject(Message::tms, [](auto& tms, auto& m) { return tms.filter(m.read == false); })`. */
    template <class K, class F>
    void inject(const Tms<K>& model, const F& query) {
        const auto item = std::make_shared<K>();
        const Tms<K> from = model.with(*item).lazy();
        from.asked()->owned = { item };                     // la variable vit autant que la requête
        const Tlist<K> asked = query(from, *item);
        if (!isSaveRaw()) return injectQuery(asked.tms());
        const std::string server = model.serverName(), command = asked.build4server();
        if (!server.empty() && !command.empty()) param("t_cmd_" + server, command);
    }

private:
    static TFlow<T> newFlow() { return TFlow<T>(Tms<T>(), TFlow<T>::Mode::MANUAL, 25); }
    static Told told(const TFlow<T>& flow, Result result) {
        return [flow, result = std::move(result)](bool served) {
            TFlow<T> mine = flow;
            if (result) result(served ? &mine : nullptr);
        };
    }
    void doAsk(bool pull, const std::optional<Tlist<T>>& query, Result result) {
        TFlow<T> flow = newFlow();
        ask(pull, query ? static_cast<const TmsGb&>(query->tms()) : mainModel(), flow.gb(), told(flow, std::move(result)));
    }
    template <class F>
    void begin(F work, Result result) {
        const bool direct = levelOf(optimization()).disableDeepLink;
        const auto given = std::make_shared<std::optional<TFlow<T>>>();
        start([work = std::move(work), given](Told done) {
            work([given, done](TFlow<T>* flow) {
                if (flow) given->emplace(*flow);
                done(flow != nullptr);
            });
        }, [result = std::move(result), given, direct](bool served) {
            if (served && direct) (*given)->disableDeepLink();
            if (result) result(served ? &**given : nullptr);
        });
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::TFeature;
}
