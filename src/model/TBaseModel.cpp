/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "model/TBaseModel.h"
#include <algorithm>
#include <stdexcept>
#include "extension/synchronization/TSyncEngine.h"
#include "field/utils/TDeepLink.h"
#include "modeler/TModeler.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

// ---------------------------------------------------------------- copies

TBaseModel::TBaseModel(TBaseModel&& o) noexcept
    : Tob(std::move(o)), _id(std::move(o._id)), id(std::move(o.id)), meta(std::move(o.meta)), _alive(std::move(o._alive)), _null(o._null) {
    if (_alive) *_alive = this;
}

TBaseModel& TBaseModel::operator=(const TBaseModel& o) {
    if (this == &o) return *this;
    Tob::operator=(o);                                      // d'abord : les champs savent alors que tout l'objet est copié
    _id = o._id;
    id = o.id;
    meta = o.meta;
    _null = o._null;
    _alive = nullptr;                                       // ce n'est plus le même objet : rien à y remettre
    return *this;
}

TBaseModel& TBaseModel::operator=(TBaseModel&& o) noexcept {
    if (this == &o) return *this;
    Tob::operator=(std::move(o));
    _id = std::move(o._id);
    id = std::move(o.id);
    meta = std::move(o.meta);
    _null = o._null;
    _alive = std::move(o._alive);
    if (_alive) *_alive = this;
    return *this;
}

std::weak_ptr<TBaseModel*> TBaseModel::alive() {
    if (!_alive) _alive = std::make_shared<TBaseModel*>(this);
    return _alive;
}

// ---------------------------------------------------------------- dans la base

TmsGb& TBaseModel::manager() const {
    if (TmsGb* tms = clazz().manager()) return *tms;
    throw std::logic_error(clazz().name() + " : ce modèle n'a pas de TM_MANAGER");
}

int TBaseModel::save() { return save(false); }
int TBaseModel::save(bool fromServer) { return manager().keep(fromServer, { this }); }
int TBaseModel::create() { return manager().createRows({ this }); }
int TBaseModel::update() { return manager().updateRows({ this }); }
int TBaseModel::del() { return del(false); }
int TBaseModel::del(bool fromServer) { return manager().remove(fromServer, { this }); }

bool TBaseModel::operator==(const TBaseModel& o) const {
    if (this == &o) return true;
    if (!clazz().equals(o.clazz())) return false;
    return (_id.exists() && o._id.exists() && _id.get() == o._id.get()) || (id.exists() && o.id.exists() && id.get() == o.id.get());
}

std::shared_ptr<TServerConfigBase> TBaseModel::onSync() const { return TModeler::getInstance().syncEngine().newServerConfig(); }

// ---------------------------------------------------------------- ses champs et ses liens

BaseField* TBaseModel::field(const std::string& name) {
    const Tattr* a = clazz().getAttr(name);
    return a ? &a->of(*this) : nullptr;
}

std::vector<ModelFieldGb*> TBaseModel::modelFields() {
    std::vector<ModelFieldGb*> all;
    for (const Tattr* a : clazz().links()) all.push_back(static_cast<ModelFieldGb*>(&a->of(*this)));
    return all;
}

std::vector<ListFieldGb*> TBaseModel::listFields() {
    std::vector<ListFieldGb*> all;
    for (const Tattr* a : clazz().lists()) all.push_back(static_cast<ListFieldGb*>(&a->of(*this)));
    return all;
}

void TBaseModel::resolveDeepLink() {
    for (ModelFieldGb* link : modelFields()) link->resolveDeepLink();
    for (ListFieldGb* list : listFields()) list->resolveDeepLink();
}

void TBaseModel::resolveDeepLink(int depth) { TDeepLink::limited(depth, [&] { resolveDeepLink(); }); }

void TBaseModel::clearLocalLinks(bool contentLink) { clearLocalLinks({}, contentLink); }

void TBaseModel::clearLocalLinks(const std::vector<const TmsGb*>& excludes, bool contentLink) {
    if (!contentLink) return;
    const auto kept = [&](const Tclass* target) { return std::any_of(excludes.begin(), excludes.end(), [&](const TmsGb* tms) { return target && tms->modelClass()->equals(*target); }); };
    for (ModelFieldGb* link : modelFields()) if (!kept(link->getTargetModel())) link->clearLocalLink();
    for (ListFieldGb* list : listFields()) if (!kept(list->getTargetModel())) list->clearLocalLinks();
}

void TBaseModel::notifyDicts(const TBaseModel& it, bool contentDict) {
    if (!contentDict || !family(it)) return;
    for (const Tattr* a : clazz().lists()) {
        BaseField& mine = a->of(*this);
        if (mine.empty()) mine.setValue(a->of(it).getValue());
    }
}

std::vector<std::shared_ptr<TBaseModel>> TBaseModel::cited(const Tclass& c) const {
    std::vector<std::shared_ptr<TBaseModel>> found;
    for (const Tattr* a : clazz().links()) {
        const auto& link = static_cast<const ModelFieldGb&>(a->of(*this));
        if (link.linkedTo(c)) if (auto item = link.item()) found.push_back(std::move(item));
    }
    for (const Tattr* a : clazz().lists()) {
        const auto& list = static_cast<const ListFieldGb&>(a->of(*this));
        if (list.linkedTo(c)) for (auto& item : list.items()) found.push_back(std::move(item));
    }
    return found;
}

std::vector<std::shared_ptr<TBaseModel>> TBaseModel::collect(const Tclass& c, int depth, bool changed) const {
    std::vector<std::shared_ptr<TBaseModel>> found;
    Seen seen;
    collect(c, depth, changed, seen, found);
    return found;
}

void TBaseModel::collect(const Tclass& c, int depth, bool changed, Seen& seen, std::vector<std::shared_ptr<TBaseModel>>& found) const {
    if (depth < 0) return;
    const auto visit = [&](const std::shared_ptr<TBaseModel>& item) {
        const Tclass& its = item->clazz();
        // Un objet jamais enregistré n'a pas de clé : son adresse le distingue.
        const std::int64_t key = item->isSaved() || item->isServed() ? item->sKey() : static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(item.get()));
        if (!seen.emplace(&its, key).second) return;
        if (its.equals(c) && (!changed || item->onCreate() || item->onUpdate())) found.push_back(item);
        item->collect(c, depth - 1, changed, seen, found);
    };
    for (const Tattr* a : clazz().links()) if (const auto item = static_cast<const ModelFieldGb&>(a->of(*this)).item()) visit(item);
    for (const Tattr* a : clazz().lists()) if (a->name != "linkers") for (const auto& item : static_cast<const ListFieldGb&>(a->of(*this)).items()) visit(item);      // qui cite cet objet : rien à suivre
}

} // namespace ai::tambo::tmodeler
