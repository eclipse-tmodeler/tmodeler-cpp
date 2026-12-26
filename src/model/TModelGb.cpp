/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "model/TModelGb.h"
#include "db/TdbAtomic.h"
#include "extension/synchronization/core/TServerConfigBase.h"
#include "field/utils/TDeepLink.h"
#include "ms/data/TdataStates.h"

namespace ai::tambo::tmodeler {

namespace {

/** Avec ceux des autres objets du même enregistrement, s'il y en a un. */
void write(const std::shared_ptr<Tstate>& state) {
    TdataStates* all = TdataStates::open();
    if (!all) Tstate::tms.keep(false, { state.get() }, nullptr, false);
    else if (!all->isFresh(state.get())) all->add(state);
}

} // namespace

std::shared_ptr<Tstate> TModelGb::liveState() const {
    if (auto mine = _state.held()) return std::static_pointer_cast<Tstate>(std::move(mine));
    if (_state.dep() == 0) return nullptr;
    return std::static_pointer_cast<Tstate>(TDeepLink::limited(1, [&] { return _state.known(); }));
}

void TModelGb::initStates() {
    if (!_state.empty()) return;
    const auto mine = std::make_shared<Tstate>();
    mine->created = mine->updated = TimeField::now();
    Tstate::tms.keep(false, { mine.get() }, nullptr, false);
    _state = mine;
}

ProcessType TModelGb::saveX(bool fromServer, bool manualServe) {
    const bool sends = manualServe || autoServe();
    const auto mine = liveState();
    if (mine) {
        (fromServer ? mine->uploaded : mine->updated) = TimeField::now();
        write(mine);
    }
    return sends && (onCreate() || (mine && !fromServer)) ? ProcessType::SERVE : ProcessType::NONE;
}

ProcessType TModelGb::deleteX(bool fromServer, bool manualServe) {
    if (!isSaved()) return ProcessType::NONE;
    // Confirmé par le serveur : la ligne part, même si l'application l'avait déjà marquée supprimée.
    if (fromServer) return ProcessType::DIRECT;
    if (onActionDelete()) return ProcessType::NONE;
    const auto mine = liveState();
    if (!isServed() || !mine) return ProcessType::DIRECT;
    mine->deleted = TimeField::now();
    write(mine);
    return manualServe || autoServe() ? ProcessType::SERVE : ProcessType::NONE;
}

void TModelGb::stop() {
    const auto mine = exists() ? liveState() : nullptr;
    if (!mine) return;
    TdbAtomic::undo([mine, before = mine->stopped.getValue()] { mine->stopped.setValue(before); });
    mine->stopped = TimeField::now();
    mine->save();
}

bool TModelGb::onUpdate() const {
    const auto mine = isServed() ? liveState() : nullptr;
    return mine && mine->updated.exists() && mine->uploaded.exists() && mine->updated.get() > mine->uploaded.get();
}

bool TModelGb::onActionDelete() const {
    const auto mine = liveState();
    return mine && mine->deleted.exists();
}

bool TModelGb::onStopped() const {
    const auto mine = liveState();
    return mine && mine->stopped.exists();
}

void TModelGb::applyUpload() {
    if (const auto mine = liveState()) {
        mine->uploaded = TimeField::now();
        mine->save(true);
    }
}

bool TModelGb::autoServe() const {
    if (!manager().baseServerConfig()->autoSync) return false;
    const auto mine = onSync();
    return mine && mine->isConfig();
}

bool TModelGb::contentLink(const TBaseModel& t, const std::string& field) const {
    for (const auto& one : linkers.items()) {
        const auto& link = static_cast<const Tlinker&>(*one);
        if (link.model.get() == t.getModelName() && link.field.get() == field && link.fk.get() == t._id.get()) return true;
    }
    return false;
}

void TModelGb::notifyLinks() {
    const std::shared_ptr<TBaseModel> mine(std::shared_ptr<void>(), this);     // prêté le temps d'un enregistrement
    for (const auto& one : linkers.items()) {
        const auto& link = static_cast<const Tlinker&>(*one);
        const auto item = link.item();
        const Tattr* a = item ? item->clazz().getAttr(link.field.get()) : nullptr;
        if (!a) continue;
        BaseField& f = a->of(*item);
        if (f.link()) static_cast<ModelFieldGb&>(f).cite(mine);
        else if (f.links()) static_cast<ListFieldGb&>(f).add(mine);
        item->save();
    }
}

} // namespace ai::tambo::tmodeler
