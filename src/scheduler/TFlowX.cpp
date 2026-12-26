/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "scheduler/TFlowX.h"

#include <algorithm>
#include <atomic>

#include "model/TBaseModel.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace {

using Items = TFlowX::Items;
using Row = TFlowX::Row;

std::shared_ptr<TBaseModel> fresh(const TmsGb& tms) { return std::static_pointer_cast<TBaseModel>(tms.modelClass()->create()); }
std::shared_ptr<TBaseModel> none(const TmsGb& tms) { auto v = fresh(tms); v->null(true); return v; }

struct Step {
    TmsGb tms;
    bool resolve;
    std::function<Tx(StepSpec&, TBaseModel&, TBaseModel*)> build;

    TmergeStep ask(TBaseModel* before) const {
        TmergeStep s(tms, resolve);
        s.filter = build(s.spec, *s.item, before);
        return s;
    }
};

void counted(const StepSpec& spec) { if (spec.size != 0) refuse("TFlowX : le nombre de lignes se donne à TFlowX(n) ; `size` ne sert que dans `merge`"); }

/** Une étape `from` ou `then`, et les `merge` qui la suivent : une seule requête. */
struct Group {
    Step first;
    /** Le plus récent d'abord, si l'étape ne dit rien. */
    bool latest;
    std::vector<Step> merged;

    const Step& last() const { return merged.empty() ? first : merged.back(); }

    /** Les objets de chaque ligne, un par étape. [only] : seulement les lignes de cet objet de la première étape, dont le filtre n'est pas relu. */
    std::vector<Items> run(TBaseModel* before, int offset, int count, const std::shared_ptr<TBaseModel>& only = nullptr) const {
        std::vector<Items> all;
        TGate::dataAwait(first.tms, [&] {
            if (merged.empty()) alone(all, before, offset, count);
            else together(all, before, offset, count, only);
        });
        return all;
    }

    /** Une étape qui n'a rien trouvé. */
    void missing(Items& row) const {
        row.push_back(none(first.tms));
        for (const Step& s : merged) row.push_back(none(s.tms));
    }

private:
    void alone(std::vector<Items>& all, TBaseModel* before, int offset, int count) const {
        const TmsGb& tms = first.tms;
        if (tms.isEmpty()) return;
        const TmergeStep s = first.ask(before);
        counted(s.spec);
        const std::shared_ptr<Tquery> q = tms.open(TmsGb::Items{ s.item.get() });
        q->deepLink = first.resolve;
        if (!s.filter.empty()) tms.where(*q, s.filter);
        std::vector<Tx> order = s.spec.orders();
        if (order.empty()) order.emplace_back(&s.item->_id, latest ? Top::Desc : Top::Asc);
        tms.sort(*q, order);
        if (!s.spec.group.empty()) tms.group(*q, { s.spec.group.all()[0].field });
        q->builder.limit(count).offset(offset + s.spec.skip);
        tms.read(*q, [&](TBaseModel** parts) {
            all.push_back({ fresh(tms) });
            parts[0] = all.back()[0].get();
        });
    }

    void together(std::vector<Items>& all, TBaseModel* before, int offset, int count, const std::shared_ptr<TBaseModel>& only) const {
        std::vector<TmergeStep> steps = { first.ask(before) };
        for (const Step& s : merged) steps.push_back(s.ask(nullptr));
        counted(steps[0].spec);
        const int skip = only ? 0 : offset + steps[0].spec.skip;
        if (only) {
            steps[0].filter = Tx();
            if (!only->isCreated()) {
                if (std::any_of(steps.begin(), steps.end(), [](const TmergeStep& s) { return !s.filter.empty(); })) return;
                all.emplace_back();
                missing(all.back());
                return;
            }
        }
        Tmerge(std::move(steps)).rows(count, skip, [&](TBaseModel** parts) {
            all.emplace_back();
            all.back().push_back(fresh(first.tms));
            for (const Step& s : merged) all.back().push_back(fresh(s.tms));
            for (std::size_t i = 0; i < all.back().size(); i++) parts[i] = all.back()[i].get();
        }, latest, only ? only->_id.get() : 0);
    }
};

bool rooted(const Row& row, std::int64_t id) { return row.root()._id.get() == id; }

} // namespace

struct TFlowX::Core {
    explicit Core(int size) : size(size) {}

    const int size;
    /** `from` et ce qui suit : un groupe par `from` et par `then`. */
    std::vector<Group> groups;
    std::atomic<int> offset{ 0 }, epoch{ 0 };
    MutableStateFlow<std::vector<Row>> rows;
    MutableStateFlow<bool> isLoading, isComplete;
    MutableStateFlow<std::string> error;

    const Group& start() const {
        if (groups.empty()) refuse("TFlowX : `from` non défini");
        return groups.front();
    }
    /** [row] : les objets de la première requête ; les étapes `then` sont résolues à la suite. */
    Row build(Items row) const {
        for (std::size_t i = 1; i < groups.size(); i++) {
            const std::shared_ptr<TBaseModel> before = row.back();
            std::vector<Items> found;
            if (!before->isNull()) found = groups[i].run(before.get(), 0, 1);
            if (found.empty()) groups[i].missing(row);
            else row.insert(row.end(), found[0].begin(), found[0].end());
        }
        return Row(std::move(row));
    }
    /** Les lignes de cet objet de départ : une seule, ou celles de la fusion qui le contient. */
    std::vector<Row> rowsOf(const std::shared_ptr<TBaseModel>& root) const {
        std::vector<Items> heads;
        if (start().merged.empty()) heads.push_back({ root });
        else heads = start().run(nullptr, 0, 0, root);
        std::vector<Row> all;
        for (Items& one : heads) {
            one[0] = root;
            all.push_back(build(std::move(one)));
        }
        return all;
    }
    void back(int lines) { offset = std::max(0, offset.load() - lines); }
};

void TFlowX::Row::wrong(std::size_t step, const Tclass& asked) const {
    refuse("TFlowX : l'étape " + std::to_string(step + 1) + " est un " + (*this)[step].clazz().name() + ", pas un " + asked.name());
}

TFlowX::TFlowX(int size) : TFlowX(std::make_shared<Core>(size)) {}
TFlowX::TFlowX(std::shared_ptr<Core> core) : rows(core->rows), isLoading(core->isLoading), isComplete(core->isComplete), error(core->error), _core(std::move(core)) {}

// ---------------------------------------------------------------- les étapes

TFlowX& TFlowX::begin(const TmsGb& tms, bool resolveLinks, Ask ask) {
    if (!_core->groups.empty()) refuse("TFlowX : `from` déjà défini");
    _core->groups.push_back({ { tms, resolveLinks, std::move(ask) }, false, {} });
    return *this;
}

TFlowX& TFlowX::follow(const TmsGb& tms, bool resolveLinks, Ask ask, const Tclass& before) {
    if (_core->groups.empty()) refuse("TFlowX : appeler `from` avant `then`");
    const Tclass& last = *_core->groups.back().last().tms.modelClass();
    if (!last.equals(before)) refuse("TFlowX : l'étape d'avant est un " + last.name() + ", pas un " + before.name());
    _core->groups.push_back({ { tms, resolveLinks, std::move(ask) }, true, {} });
    return *this;
}

TFlowX& TFlowX::add(const TmsGb& tms, bool resolveLinks, Ask ask) {
    if (_core->groups.empty()) refuse("TFlowX : appeler `from` avant `merge`");
    _core->groups.back().merged.push_back({ tms, resolveLinks, std::move(ask) });
    return *this;
}

// ---------------------------------------------------------------- charger

void TFlowX::load(OnRow onRow, OnLoaded onLoaded, OnError onError) {
    const std::shared_ptr<Core> me = _core;
    me->start();
    if (me->isComplete.value() || !me->isLoading.compareAndSet(false, true)) return;
    const int epoch = me->epoch;
    TGate::back([me, epoch, onRow = std::move(onRow), onLoaded = std::move(onLoaded)] {
        std::vector<Row> batch;
        {
            struct End { Core& me; int epoch; ~End() { if (me.epoch == epoch) me.isLoading.value(false); } } const end{ *me, epoch };
            me->error.value("");
            std::vector<Items> roots = me->start().run(nullptr, me->offset, me->size);           // une requête : `size` lignes
            if (me->epoch != epoch) return;
            me->offset += static_cast<int>(roots.size());
            if (static_cast<int>(roots.size()) < me->size) me->isComplete.value(true);
            for (Items& one : roots) {
                const Row row = me->build(std::move(one));                                       // une requête par étape `then`
                if (me->epoch != epoch) return;
                batch.push_back(row);
                me->rows.update([&](std::vector<Row>& all) { all.push_back(row); });
                if (onRow) onRow(row);                                                           // livrée avant de préparer la suivante
            }
        }
        if (onLoaded) onLoaded(batch);
    }, [me, onError = std::move(onError)](const std::exception& e) {
        me->error.value(e.what());
        if (onError) onError(e);
    });
}

void TFlowX::cancel() {
    _core->epoch++;
    _core->isLoading.value(false);
}

void TFlowX::remove(std::int64_t rootId) {
    int removed = 0;
    _core->rows.update([&](std::vector<Row>& all) {
        const auto kept = std::remove_if(all.begin(), all.end(), [&](const Row& r) { return rooted(r, rootId); });
        removed = static_cast<int>(all.end() - kept);
        all.erase(kept, all.end());
    });
    _core->back(removed);
}

void TFlowX::replace(std::shared_ptr<TBaseModel> root, OnRow onRow) {
    _core->start();
    const std::int64_t id = root->_id.get();
    const auto here = _core->rows.now();
    if (std::none_of(here->begin(), here->end(), [&](const Row& r) { return rooted(r, id); })) return;
    TGate::back([me = _core, root = std::move(root), id, onRow = std::move(onRow)] {
        const std::vector<Row> fresh = me->rowsOf(root);
        int removed = 0;
        me->rows.update([&](std::vector<Row>& all) {
            std::vector<Row> kept;
            std::size_t at = 0;
            for (const Row& r : all) {
                if (!rooted(r, id)) kept.push_back(r);
                else if (removed++ == 0) at = kept.size();
            }
            if (removed == 0) return;
            kept.insert(kept.begin() + static_cast<std::ptrdiff_t>(at), fresh.begin(), fresh.end());
            all = std::move(kept);
        });
        if (removed > 0) me->back(removed - static_cast<int>(fresh.size()));
        if (onRow) for (const Row& r : fresh) onRow(r);
    });
}

void TFlowX::prepend(std::shared_ptr<TBaseModel> root, OnRow onRow) {
    _core->start();
    TGate::back([me = _core, root = std::move(root), onRow = std::move(onRow)] {
        const std::vector<Row> fresh = me->rowsOf(root);
        me->rows.update([&](std::vector<Row>& all) {
            std::vector<Row> next = fresh;
            for (const Row& r : all) if (!rooted(r, root->_id.get())) next.push_back(r);
            all = std::move(next);
        });
        if (onRow) for (const Row& r : fresh) onRow(r);
    });
}

void TFlowX::recycle(int keep) {
    const int n = std::max(0, keep);
    _core->rows.update([&](std::vector<Row>& all) { if (static_cast<int>(all.size()) > n) all.erase(all.begin() + n, all.end()); });
    _core->offset = n;
    _core->isComplete.value(false);
}

void TFlowX::reset() {
    _core->epoch++;
    _core->isLoading.value(false);
    _core->rows.value({});
    _core->offset = 0;
    _core->isComplete.value(false);
}

} // namespace ai::tambo::tmodeler
