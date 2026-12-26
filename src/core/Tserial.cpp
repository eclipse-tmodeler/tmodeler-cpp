/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Tserial.h"

#include "core/Json.h"
#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

Tany cell(const Json& v) {
    if (v.is_null()) return Tany();
    if (v.is_string()) return Tany(v.get<std::string>());
    if (v.is_boolean()) return Tany(static_cast<std::int64_t>(v.get<bool>() ? 1 : 0));
    if (v.is_number_float()) return Tany(v.get<double>());
    if (v.is_number()) return Tany(v.get<std::int64_t>());
    return Tany(v.dump(-1, ' ', false, Json::error_handler_t::replace));
}

Json toJsonValue(const Tany& v) {
    if (auto i = std::get_if<std::int64_t>(&v)) return Json(*i);
    if (auto d = std::get_if<double>(&v)) return Json(*d);
    if (auto s = std::get_if<std::string>(&v)) return Json(*s);
    return Json();
}

void Tserial::serialize(Json& json, const std::string& key, const BaseField& field) const {
    const Tany& v = field.getValue();
    if (absent(v)) return;
    const auto* text = field.isJson() ? std::get_if<std::string>(&v) : nullptr;
    if (!text) {
        json[key] = toJsonValue(v);
        return;
    }
    Json inner = Json::parse(*text, nullptr, false);
    json[key] = inner.is_discarded() ? Json() : std::move(inner);
}

void Tserial::deserialize(const Json& json, const std::string& key, BaseField& field) const {
    const auto it = json.find(key);
    if (it != json.end() && !it->is_null()) field.setValue(cell(*it));
}

} // namespace ai::tambo::tmodeler
