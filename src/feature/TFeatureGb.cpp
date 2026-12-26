/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "feature/TFeatureGb.h"
#include <stdexcept>
#include "core/Log.h"
#include "db/Tdb.h"
#include "extension/synchronization/TSyncEngine.h"
#include "extension/synchronization/core/RequestConfigBase.h"
#include "feature/FeatureLock.h"
#include "model/TBaseModel.h"
#include "modeler/TModeler.h"
#include "ms/filter/Tquery.h"
#include "scheduler/TFlowGb.h"
#include "scheduler/TGate.h"

namespace ai::tambo::tmodeler {

std::shared_ptr<TFeatureGb> TFeatureGb::self() {
    if (auto mine = weak_from_this().lock()) return mine;
    throw std::logic_error("TModeler : une fonctionnalité se crée par `std::make_shared<MaFonctionnalite>(…)` : elle doit vivre jusqu'à la réponse");
}

// ---------------------------------------------------------------- ses modèles

const std::vector<TmsGb>& TFeatureGb::models() const {
    std::call_once(_once, [this] {
        _models = modelsMain();
        for (const TmsGb& one : modelsLinked()) _models.push_back(one);
    });
    return _models;
}

const TmsGb& TFeatureGb::mainModel() const {
    if (models().empty()) throw std::logic_error("TModeler : cette fonctionnalité n'a aucun modèle ; il lui faut `modelsMain()`");
    return models().front();
}

const TApp* TFeatureGb::app() const {
    try { return TModeler::getInstance().appOf(mainModel().db()->dbName); }
    catch (const std::exception&) { return nullptr; }           // aucune base : la demande échouera d'elle-même
}

ResponseMode TFeatureGb::responseMode() const { return levelOf(optimization()).responseMode.value_or(ResponseMode::FILE); }

std::shared_ptr<TServerConfigBase> TFeatureGb::onSync() const { return TModeler::getInstance().syncEngine().newServerConfig(); }

// ---------------------------------------------------------------- où elle en est

TFeatureGb& TFeatureGb::observer(FeatureObserver block) {
    std::lock_guard<std::mutex> g(_lock);
    _observer = std::move(block);
    return *this;
}

void TFeatureGb::publish(Stage stage, std::optional<int> subProgress, std::optional<std::string> message, std::optional<std::string> error) {
    FeatureObserver told;
    {
        std::lock_guard<std::mutex> g(_lock);
        told = _observer;
    }
    if (!told) return;
    TGate::main([told, event = FeatureEvent{ stage, computeProgress(stage, subProgress), subProgress, std::move(message), std::move(error) }] { told(event); });
}

void TFeatureGb::parsing(const std::string& data) {
    {
        std::lock_guard<std::mutex> g(_lock);
        _tracker = std::make_unique<SubProgressTracker>(data.size());
    }
    publish(Stage::PARSING, 0);
}

void TFeatureGb::progress(std::size_t read) {
    int now = 0;
    {
        std::lock_guard<std::mutex> g(_lock);
        if (!_observer) return;
        if (_tracker) now = _tracker->update(read);
    }
    publish(Stage::PARSING, now);
}

void TFeatureGb::updater(const TBaseModel& input) { progress(input.data().size()); }

void TFeatureGb::update(const std::vector<TBaseModel*>& inputs) {
    {
        std::lock_guard<std::mutex> g(_lock);
        if (!_observer) return;                                  // personne ne regarde : ne rien écrire en JSON pour rien
    }
    std::size_t read = 0;
    for (const TBaseModel* one : inputs) read += one->data().size() + 1;
    progress(read);
}

// ---------------------------------------------------------------- ce qui part

void TFeatureGb::inject(const Objects& items) {
    if (items.empty()) return;
    std::lock_guard<std::mutex> g(_lock);
    Objects& mine = _items[items.front()->getModelName()];
    mine.insert(mine.end(), items.begin(), items.end());
}

TFeatureGb::Objects TFeatureGb::getItems(const TmsGb& model) const {
    std::lock_guard<std::mutex> g(_lock);
    const auto it = _items.find(model.name());
    return it == _items.end() ? Objects() : it->second;
}

void TFeatureGb::clearItems() {
    std::lock_guard<std::mutex> g(_lock);
    _items.clear();
}

void TFeatureGb::injectQuery(const TmsGb& query) {
    const std::string server = query.serverName();
    if (server.empty()) return;
    std::lock_guard<std::mutex> g(_lock);
    _queries.emplace(server, query);
}

void TFeatureGb::param(const std::string& label, const std::string& value) {
    std::lock_guard<std::mutex> g(_lock);
    _params[label] = value;
}

void TFeatureGb::getParams(std::map<std::string, std::string>& params) {
    std::lock_guard<std::mutex> g(_lock);
    for (const auto& [label, value] : _params) params[label] = value;
    for (const auto& [server, query] : _queries) params["t_cmd_" + server] = query.build4server();
}

std::string TFeatureGb::data(const std::vector<TBaseModel*>& firstMainInstances) {
    return TModeler::getInstance().syncEngine().featureDeep->data(*this, firstMainInstances);
}

// ---------------------------------------------------------------- la demande

void TFeatureGb::start(std::function<void(Told)> work, Told result) {
    const auto me = self();
    publish(Stage::FS_RECEIVED);
    TGate::back([me, work = std::move(work), result = std::move(result)] {
        FeatureLock::controlled(me->app(), [me, work, result](const FeatureLock::Done& done) {
            const auto told = [me, done, result](bool served) {     // elle vit jusqu'à la réponse, même si personne ne la garde
                done();
                TGate::main([result, served] { result(served); });
            };
            try { work(told); }
            catch (const std::exception& e) {
                Log::tm(std::string("TFeature : ") + e.what());
                told(false);
            }
        });
    });
}

bool TFeatureGb::begun(const Told& result) {
    publish(Stage::FS_STARTED);
    if (mainModel().ready()) return true;
    result(false);
    return false;
}

void TFeatureGb::push(const Objects& items, const std::shared_ptr<TFlowGb>& flow, Told result) {
    if (!begun(result)) return;
    if (items.empty() || isFlashMode()) {
        inject(items);
        forcePush = true;
        refresh(false, mainModel(), flow, [me = self(), result = std::move(result)](bool served) { me->forcePush = false; result(served); });
        return;
    }
    const TmsGb from = mainModel().asking(flow, self());
    TmsGb::Items all;
    for (const auto& one : items) all.push_back(one.get());
    from.serve(all, [result = std::move(result)](const Objects* served) { result(served != nullptr); });
}

void TFeatureGb::ask(bool pull, const TmsGb& query, const std::shared_ptr<TFlowGb>& flow, Told result) {
    if (begun(result)) refresh(pull, query, flow, std::move(result));
}

void TFeatureGb::refresh(bool pull, const TmsGb& query, const std::shared_ptr<TFlowGb>& flow, Told result) {
    query.asking(flow, self()).serveRefresh({}, std::make_shared<RequestConfigBase>(pull), [result = std::move(result)](const Objects* served) { result(served != nullptr); });
}

// ---------------------------------------------------------------- ce qui revient

void TFeatureGb::fill(TFlowGb& flow, const KeysType& keys) {
    flow.availableCount(static_cast<int>(keys.size()));
    flow.only(keys);
}

void TFeatureGb::received(const TmsGb& model, KeysType keys) {
    std::lock_guard<std::mutex> g(_lock);
    const auto flow = _flows.find(model.name());
    if (flow != _flows.end()) fill(*flow->second, keys);
    _received[model.name()] = std::move(keys);
}

std::shared_ptr<TFlowGb> TFeatureGb::flowOf(const TmsGb& model) const {
    std::lock_guard<std::mutex> g(_lock);
    const auto it = _flows.find(model.name());
    return it == _flows.end() ? nullptr : it->second;
}

void TFeatureGb::keep(const TmsGb& model, const std::shared_ptr<TFlowGb>& flow) {
    std::lock_guard<std::mutex> g(_lock);
    const auto keys = _received.find(model.name());
    if (keys != _received.end()) fill(*flow, keys->second);
    _flows[model.name()] = flow;
}

void TFeatureGb::handleNotification(TBaseModel& notif, const std::function<void(bool)>& result) {
    TModeler::getInstance().syncEngine().featureDeep->handleNotification(*this, notif, result);
}

} // namespace ai::tambo::tmodeler
