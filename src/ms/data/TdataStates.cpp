/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TdataStates.h"
#include <algorithm>
#include "model/TModelGb.h"

namespace ai::tambo::tmodeler {

namespace { thread_local TdataStates* current = nullptr; }

TdataStates::TdataStates(bool fromServer) : _fromServer(fromServer), _before(current) { current = this; }
TdataStates::~TdataStates() { current = _before; }
TdataStates* TdataStates::open() { return current; }

void TdataStates::create(const TmsGb::Items& items) {
    if (items.empty() || !items.front()->clazz().getAttr("_state")) return;
    std::vector<TModelGb*> owners;
    for (TBaseModel* item : items) if (static_cast<TModelGb*>(item)->_state.empty()) owners.push_back(static_cast<TModelGb*>(item));
    if (owners.empty()) return;
    const LocalDateTime now = TimeField::now();
    std::vector<std::shared_ptr<Tstate>> all;
    TmsGb::Items rows;
    for (std::size_t i = 0; i < owners.size(); i++) {
        all.push_back(std::make_shared<Tstate>());
        all.back()->created = now;
        all.back()->updated = now;
        if (_fromServer) all.back()->uploaded = now;
        rows.push_back(all.back().get());
    }
    if (Tstate::tms.keep(false, rows, nullptr, false) == 0) return;
    for (std::size_t i = 0; i < owners.size(); i++) owners[i]->_state = all[i];
    _fresh = std::move(all);
    std::sort(_fresh.begin(), _fresh.end());
}

bool TdataStates::isFresh(const Tstate* state) const {
    const auto it = std::lower_bound(_fresh.begin(), _fresh.end(), state, [](const std::shared_ptr<Tstate>& a, const Tstate* b) { return a.get() < b; });
    return it != _fresh.end() && it->get() == state;
}

void TdataStates::flush() {
    TmsGb::Items rows;
    for (const auto& state : _changed) rows.push_back(state.get());
    if (!rows.empty()) Tstate::tms.keep(false, rows, nullptr, false);
    _changed.clear();
}

} // namespace ai::tambo::tmodeler
