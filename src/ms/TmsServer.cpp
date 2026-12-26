/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <algorithm>
#include <mutex>
#include "db/Tdb.h"
#include "extension/synchronization/core/RequestConfigBase.h"
#include "extension/synchronization/core/TServerConfigBase.h"
#include "ms/TmsGb.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

namespace { using Found = std::vector<std::shared_ptr<TBaseModel>>; }

std::shared_ptr<TServerConfigBase> TmsGb::serverConfig() const { return static_cast<const TBaseModel&>(modelClass()->prototype()).onSync(); }

std::string TmsGb::serverName() const {
    const auto config = serverConfig();
    return config ? config->getModelName().value_or("") : "";
}

std::shared_ptr<TServerConfigBase> TmsGb::baseServerConfig() const {
    static const auto* none = new std::shared_ptr<TServerConfigBase>(std::make_shared<TServerConfigBase>());
    const auto mine = db()->serverConfig;
    return mine ? mine : *none;
}

TmsGb TmsGb::asking(std::shared_ptr<TFlowGb> flow, std::shared_ptr<TFeatureGb> feature) const {
    TmsGb r(_cores, _count, open());
    r._query->flow = std::move(flow);
    r._query->feature = std::move(feature);
    return r;
}

void TmsGb::serve(const Items& items, const ServedItems& result) const {
    Sending all;
    for (const TBaseModel* o : items) sort(*o, all);
    send(all, result);
}

/** Les créations et les modifications partent à part ; [result] est appelé une fois, avec les réponses des deux. */
void TmsGb::send(const Sending& all, const ServedItems& result) const {
    if (!result) {
        if (!all.creates.empty()) serveCreate(all.creates);
        if (!all.updates.empty()) serveUpdate(all.updates);
        return;
    }
    struct Both { std::mutex lock; Found created, updated; int left; };
    const auto both = std::make_shared<Both>();
    both->left = (all.creates.empty() ? 0 : 1) + (all.updates.empty() ? 0 : 1);
    if (both->left == 0) { const Found none; result(&none); return; }
    const auto part = [both, result](Found Both::*into) {
        return [both, result, into](const Found* items) {
            {
                std::lock_guard<std::mutex> g(both->lock);
                if (items) (*both).*into = *items;
                if (--both->left > 0) return;
            }
            Found whole = both->created;
            whole.insert(whole.end(), both->updated.begin(), both->updated.end());
            result(&whole);
        };
    };
    if (!all.creates.empty()) serveCreate(all.creates, part(&Both::created));
    if (!all.updates.empty()) serveUpdate(all.updates, part(&Both::updated));
}

/** Le flux ou la fonctionnalité qui attend la réponse ; il ne sert que pour une demande. */
std::shared_ptr<RequestConfigBase> TmsGb::attached(bool always) const {
    const auto rc = std::make_shared<RequestConfigBase>();
    if (_query) {
        rc->flow = std::exchange(_query->flow, nullptr);
        rc->feature = std::exchange(_query->feature, nullptr);
    }
    return always || rc->isFlow() || rc->isFeature() ? rc : nullptr;
}

ResultCallback TmsGb::answered(const ServedItems& result, bool flow) const {
    if (!result) return nullptr;
    return [tms = TmsGb(_cores, 1), result, flow](const std::optional<KeysType>& ids) {
        const auto failed = [result](const std::exception&) { TGate::main([result] { result(nullptr); }); };
        if (flow) { TGate::main([result] { const Found none; result(&none); }); return; }
        TGate::data(tms, [tms, result, ids] {
            const auto items = ids ? std::make_shared<const Found>(tms.manyByKeys(*ids)) : nullptr;
            TGate::main([result, items] { result(items.get()); });
        }, failed);
    };
}

void TmsGb::serveCreate(const KeysType& keys, const ServedItems& result) const {
    const auto rc = attached(false);
    serveCreateByIds(keys, rc, answered(result, rc && rc->isFlow()));
}

void TmsGb::serveUpdate(const KeysType& keys, const ServedItems& result) const {
    const auto rc = attached(false);
    serveUpdateByIds(keys, rc, answered(result, rc && rc->isFlow()));
}

void TmsGb::serveDelete(const KeysType& keys, const ServedItems& result) const {
    const auto rc = std::make_shared<RequestConfigBase>();
    if (_query) rc->cmd = build4server();
    serveDeleteByIds(keys, rc, answered(result, false));
}

void TmsGb::serveRefresh(const KeysType& keys, std::shared_ptr<RequestConfigBase> config, const ServedItems& result) const {
    const auto mine = attached(true);
    const auto rc = config ? config : mine;
    if (_query) rc->cmd = build4server();
    rc->flow = mine->flow;
    rc->feature = mine->feature;
    serveRefreshByIds(keys, rc, answered(result, rc->isFlow()));
}

void TmsGb::serveCreateByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config, const ResultCallback& res) const {
    if (ready()) db()->notifyServer(name(), keys, res, config, true, false, false, false);
}
void TmsGb::serveUpdateByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config, const ResultCallback& res) const {
    if (ready()) db()->notifyServer(name(), keys, res, config, false, true, false, false);
}
void TmsGb::serveDeleteByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config, const ResultCallback& res) const {
    if (ready()) db()->notifyServer(name(), keys, res, config, false, false, true, false);
}
void TmsGb::serveRefreshByIds(const KeysType& keys, const std::shared_ptr<RequestConfigBase>& config, const ResultCallback& res) const {
    if (ready()) db()->notifyServer(name(), keys, res, config, false, false, false, true);
}

} // namespace ai::tambo::tmodeler
