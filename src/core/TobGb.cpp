/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/TobGb.h"

#include <algorithm>

#include "core/Json.h"
#include "core/Treflector.h"
#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

Tserial& TobGb::serial() {
    static Tserial s;
    return s;
}

TobGb& TobGb::operator=(const TobGb& o) {
    clazz();                // chaque champ sait alors qu'il est dans un objet : voir BaseField::whole
    o.clazz();
    _linked = o._linked;
    _linkLevels = o._linkLevels;
    return *this;
}

void TobGb::linked(bool enabled, int left) {
    _linked = enabled;
    _linkLevels = left;
    const Tclass& c = clazz();
    for (const Tattr* a : c.links()) a->of(*this).linked(enabled, left);
    for (const Tattr* a : c.lists()) a->of(*this).linked(enabled, left);
}

Tclass& TobGb::clazz() { return Treflector::bind(Treflector::of<TobGb>(), *this); }

Json TobGb::toJson() const {
    Json json = Json::object();
    const Tserial& s = const_cast<TobGb*>(this)->serial();
    for (const Tattr& a : clazz().getAttrs()) s.serialize(json, a.name, a.of(*this));
    return json;
}

std::string TobGb::data() const { return toJson().dump(-1, ' ', false, Json::error_handler_t::replace); }

std::string TobGb::data(const std::vector<std::string>* includes, const std::vector<std::string>* excludes) const {
    auto in = [](const std::vector<std::string>& all, const std::string& v) { return std::find(all.begin(), all.end(), v) != all.end(); };
    Json json = Json::object();
    const Tserial& s = const_cast<TobGb*>(this)->serial();
    for (const Tattr& a : clazz().getAttrs()) {
        if ((includes && !in(*includes, a.name)) || (excludes && in(*excludes, a.name))) continue;
        s.serialize(json, a.name, a.of(*this));
    }
    return json.dump(-1, ' ', false, Json::error_handler_t::replace);
}

void TobGb::fromJson(const Json& json) {
    if (!json.is_object()) return;
    const Tserial& s = serial();
    for (const Tattr& a : clazz().getAttrs()) s.deserialize(json, a.name, a.of(*this));
}

void TobGb::parse(const Json& json) { fromJson(json); }

void TobGb::parse(const std::string& json) { fromJson(Json::parse(json, nullptr, false)); }

} // namespace ai::tambo::tmodeler
