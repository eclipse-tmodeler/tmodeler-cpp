/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/observer/Twatch.h"
#include <algorithm>
#include <mutex>
#include "core/Json.h"
#include "field/base/BaseField.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

Twatch::Twatch(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, Read read)
    : _tms(item.manager()), _item(item.alive()), _copy(std::move(copy)), _key(item._id.get()), _kinds(kinds), _read(std::move(read)) {}

std::shared_ptr<TModelObserver> Twatch::start(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, Read read) {
    const auto r = std::make_shared<Twatch>(item, std::move(copy), kinds, std::move(read));
    item.manager().addObserver(r);
    return r;
}

std::shared_ptr<TModelObserver> Twatch::fields(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, const std::string& only, std::function<void(const BaseField&)> read) {
    struct Known { std::mutex lock; Json values; };
    const auto known = std::make_shared<Known>();
    known->values = item.toJson();
    return start(item, std::move(copy), kinds, [known, only, read = std::move(read)](TBaseModel& now) {
        const Json values = now.toJson();
        std::vector<const Tattr*> changed;
        {
            std::lock_guard<std::mutex> g(known->lock);
            for (const Tattr& a : now.clazz().getAttrs()) {
                if (!only.empty() && a.name != only) continue;
                const auto mine = values.find(a.name);
                const auto before = known->values.find(a.name);
                if (mine == values.end()) {
                    if (only.empty() || before == known->values.end()) continue;
                    known->values.erase(before);
                }
                else if (before != known->values.end() && *before == *mine) continue;
                else known->values[a.name] = *mine;
                changed.push_back(&a);
            }
        }
        for (const Tattr* a : changed) read(a->of(now));
    });
}

/** Sa clé locale ; 0 tant que l'objet n'est pas enregistré. */
std::int64_t Twatch::key() {
    if (_key == 0) if (const auto item = _item.lock()) _key = (*item)->_id.get();
    return _key;
}

bool Twatch::concerns(const KeysType& keys) {
    const std::int64_t mine = key();
    return mine != 0 && std::find(keys.begin(), keys.end(), mine) != keys.end();
}

void Twatch::changed(const KeysType& keys) {
    if (!concerns(keys)) return;
    if (const auto now = _tms.oneByKey(key())) _read(*now);
    else _read(*_copy);
}

void Twatch::onEmit(TBaseModel& item) {
    if (!(_kinds & EMIT)) return;
    const auto mine = _item.lock();
    if ((mine && *mine == &item) || (key() != 0 && item._id.get() == key())) _read(item);
}

} // namespace ai::tambo::tmodeler
