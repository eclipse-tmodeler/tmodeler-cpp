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

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <set>
#include <thread>
#include <utility>

#include "../ms/Tms.h"
#include "StateFlow.h"
#include "TFlowGb.h"
#include "TGate.h"

namespace ai::tambo::tmodeler {

/**
 * `TFlow` : charge une liste d'un modèle PAR LOTS, et dit à l'écran où elle en est.
 *
 *     TFlow<Book> flow(Book::tms, TFlow<Book>::Mode::MANUAL, 25);
 *     flow.filter([](auto& b) { return b.status == Status::PUBLISHED; });
 *     flow.load([](const Tlist<Book>& page) { … });              // en bas de la liste, on rappelle `load`
 *     flow.all.collect([](const Tlist<Book>& all) { … });        // tout ce qui est chargé
 *
 * `MANUAL` : un lot par `load`. `AUTO` : les lots s'enchaînent jusqu'au dernier, puis `isComplete` devient vrai.
 * Copié, c'est le même flux ; un chargement en cours va à son terme même si le `TFlow` n'existe plus.
 */
template <class T>
class TFlow {
public:
    enum class Mode { MANUAL, AUTO };
    /** Un filtre, ou un tri, écrit sur un objet : `[](auto& b) { return -b._id; }`. */
    using Ask = std::function<Tx(T&)>;
    /** Une requête entière : `[](auto& tms, auto& b) { return tms.filter(b.pages > 100).order(+b.title); }`. */
    using Query = std::function<Tlist<T>(const Tms<T>& tms, T& item)>;
    using OnLoaded = std::function<void(const Tlist<T>& page)>;

    explicit TFlow(const Tms<T>& tms, Mode mode = Mode::AUTO, int buffer = 10) : TFlow(std::make_shared<Core>(tms, mode, buffer)) {}
    /** Le même flux, sans le type de ses objets : c'est ce que la synchronisation remplit. */
    std::shared_ptr<TFlowGb> gb() const { return _core; }
    /** Le flux dont [gb] a rendu cette partie ; il doit être du même modèle. */
    static TFlow of(const std::shared_ptr<TFlowGb>& gb) { return TFlow(std::static_pointer_cast<Core>(gb)); }

    /** Celui de tous les [load] qui n'en donnent pas. */
    TFlow& filter(Ask v = nullptr) { _core->filter = std::move(v); return *this; }
    /** Faut-il suivre les liens des objets lus ? */
    TFlow& deepLinkResolve(bool enabled = true) { _core->deepLink = enabled; return *this; }
    TFlow& disableDeepLink(bool v = true) { return deepLinkResolve(!v); }
    bool isDeepLinkResolve() const { return _core->deepLink; }
    int bufferSize() const { return _core->buffer; }

    /** Le nombre d'objets qui existent, noté par l'application. */
    void availableCount(int v) { _core->available = v; }
    int availableCount() const { return _core->available; }
    bool isAvailable() const { return availableCount() > 0; }
    bool isUnavailable() const { return !isAvailable(); }

    /** Charge le lot suivant. Sans effet si un chargement est déjà en cours, ou si tout est chargé. */
    void load(OnLoaded onLoaded = nullptr) { _core->load(nullptr, nullptr, nullptr, std::move(onLoaded)); }
    void load(Ask filter, Ask order, OnLoaded onLoaded = nullptr) { _core->load(nullptr, std::move(filter), std::move(order), std::move(onLoaded)); }
    /** La même chose, avec une requête entière. */
    void fetch(Query query, OnLoaded onLoaded = nullptr) { _core->load(std::move(query), nullptr, nullptr, std::move(onLoaded)); }

    /** Le prochain [load] repart du début ; ce qui est chargé reste. */
    void restart() { _core->at(0); }
    void cursorToStart() { _core->at(0); }
    /** Il reprend après ce qui est chargé. */
    void cursorToEnd() { _core->at(static_cast<int>(_core->all.now()->size())); }
    /** Repart de zéro. */
    void reset() { _core->at(0); _core->all.value({}); }

    /** Ce que fait [pull] : demander la suite au serveur, par exemple. */
    TFlow& onPull(std::function<void()> block) { _core->onPull = std::move(block); return *this; }
    void pull() const { if (_core->onPull) _core->onPull(); }

    /** Ajoute ces objets du côté où ils arrivent : en tête si le plus récent est premier, à la fin sinon. */
    void add(const Tlist<T>& items) { _core->add(items); }
    /** Ces objets ont changé : ils quittent la liste, et y reviennent là où [add] les met. */
    void notify(const Tlist<T>& items) {
        if (items.empty()) return;
        TGate::back([core = _core, items] {
            std::set<std::int64_t> keys;
            for (const T& v : items) keys.insert(v._id.get());
            core->all.update([&](Tlist<T>& all) { all.erase(std::remove_if(all.begin(), all.end(), [&](const T& v) { return keys.count(v._id.get()) != 0; }), all.end()); });
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            core->add(items);
        });
    }
    /** Range ce qui est chargé par clé locale : `Top::Asc`, ou `Top::Desc` ; sans réponse, comme au dernier chargement. */
    void order(Top way = Top::NONE) {
        TGate::back([core = _core, way] {
            const bool up = (way == Top::NONE ? core->order.load() : way) == Top::Asc;
            core->all.update([&](Tlist<T>& all) { std::stable_sort(all.begin(), all.end(), [&](const T& a, const T& b) { return up ? a._id.get() < b._id.get() : a._id.get() > b._id.get(); }); });
        });
    }

private:
    struct Core : TFlowGb, std::enable_shared_from_this<Core> {
        Core(const Tms<T>& tms, Mode mode, int buffer) : tms(tms), mode(mode), buffer(buffer > 0 ? buffer : 1) {}

        const Tms<T> tms;
        const Mode mode;
        const int buffer;
        MutableStateFlow<Tlist<T>> all;
        MutableStateFlow<bool> isLoading, isComplete;
        std::atomic<int> offset{ 0 }, available{ 0 };
        std::atomic<bool> deepLink{ true };
        std::atomic<Top> order{ Top::Asc };
        Ask filter;
        std::function<void()> onPull;

        const TmsGb& model() const override { return tms; }
        int bufferSize() const override { return buffer; }
        void availableCount(int v) override { available = v; }
        int availableCount() const override { return available; }
        void deepLinkResolve(bool enabled) override { deepLink = enabled; }
        void only(const KeysType& keys) override { filter = [keys](T& v) { return keys.empty() ? v._id == -1 : v._id.into(keys); }; }

        void at(int place) { offset = place; isComplete.value(false); }

        void load(Query query, Ask filter, Ask order, OnLoaded onLoaded) {
            if (isComplete.value() || !isLoading.compareAndSet(false, true)) return;
            TGate::back([me = this->shared_from_this(), query = std::move(query), filter = std::move(filter), order = std::move(order), onLoaded = std::move(onLoaded)] {
                struct End { Core& me; ~End() { me.isLoading.value(false); } } const end{ *me };
                do {
                    const Tlist<T> page = TGate::dataResult(Tlist<T>(), me->tms, [&] { return me->page(query, filter, order); });
                    if (me->mode == Mode::AUTO && page.empty()) me->isComplete.value(true);
                    else if (onLoaded) onLoaded(page);
                } while (me->mode == Mode::AUTO && !me->isComplete.value());
            });
        }

        Tlist<T> page(const Query& query, const Ask& filter, const Ask& order) {
            if (tms.isEmpty() || offset >= tms.size()) return {};
            T item;
            item.clazz();
            const Tx by = order ? order(item) : +item._id;
            this->order = by.op;
            const Ask& choose = filter ? filter : this->filter;
            const Tms<T> from = tms.with(item).lazy().deepLinkResolve(deepLink);
            Tlist<T> found = query ? query(from, item) : (choose ? from.filter(choose(item)) : from.filter()).order(by);
            found = found.sub(buffer, offset).build();
            offset += buffer;
            if (!found.empty()) all.update([&](Tlist<T>& now) { append(now, found); });
            return found;
        }

        void add(const Tlist<T>& items) {
            if (items.empty()) return;
            all.update([&](Tlist<T>& now) {
                if (order == Top::Desc) { Tlist<T> next = items; append(next, now); now = std::move(next); }
                else append(now, items);
            });
        }

        /** Chaque objet une fois : celui qui est déjà là reste. */
        static void append(Tlist<T>& to, const Tlist<T>& more) {
            std::set<std::int64_t> keys;
            for (const T& v : to) keys.insert(v._id.get());
            for (const T& v : more) if (keys.insert(v._id.get()).second) to.push_back(v);
        }
    };

    explicit TFlow(std::shared_ptr<Core> core) : all(core->all), isLoading(core->isLoading), isComplete(core->isComplete), _core(std::move(core)) {}

public:
    /** Tout ce qui est chargé et gardé, chaque objet une fois. */
    StateFlow<Tlist<T>> all;
    StateFlow<bool> isLoading, isComplete;

private:
    std::shared_ptr<Core> _core;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::TFlow;
}
