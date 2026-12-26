/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "model/TModelRegistry.h"
#include <algorithm>
#include <exception>
#include <map>
#include <mutex>
#include "core/Tclass.h"
#include "ms/data/TmsCore.h"

namespace ai::tambo::tmodeler {

namespace {

struct Registry {
    std::recursive_mutex lock;                              // lire une classe construit un objet, qui peut en inscrire une autre
    std::vector<TmsCore& (*)()> waiting;
    std::map<std::string, TmsCore*> known;
};

Registry& registry() {
    static Registry* r = new Registry();
    return *r;
}

/** Les modèles inscrits depuis la dernière fois. Celui dont le `TM_SCHEMA` est faux est laissé : son erreur est dite quand on s'en sert. */
void read(Registry& r) {
    while (!r.waiting.empty()) {
        TmsCore& (*const next)() = r.waiting.back();
        r.waiting.pop_back();
        try {
            TmsCore& core = next();
            r.known.emplace(core.table(), &core);
        }
        catch (const std::exception&) {}
    }
}

} // namespace

bool TModelRegistry::add(TmsCore& (*core)()) {
    Registry& r = registry();
    std::lock_guard<std::recursive_mutex> g(r.lock);
    r.waiting.push_back(core);
    return true;
}

TmsCore* TModelRegistry::coreOf(const std::string& table) {
    Registry& r = registry();
    std::lock_guard<std::recursive_mutex> g(r.lock);
    const auto it = r.known.find(table);
    if (it != r.known.end()) return it->second;
    read(r);
    const auto now = r.known.find(table);
    return now == r.known.end() ? nullptr : now->second;
}

const Tclass* TModelRegistry::classOf(const std::string& table) {
    TmsCore* core = coreOf(table);
    return core ? &core->klass() : nullptr;
}

std::vector<const Tclass*> TModelRegistry::all() {
    Registry& r = registry();
    std::lock_guard<std::recursive_mutex> g(r.lock);
    read(r);
    std::vector<const Tclass*> all;
    for (const auto& [table, core] : r.known) all.push_back(&core->klass());
    return all;
}

} // namespace ai::tambo::tmodeler
