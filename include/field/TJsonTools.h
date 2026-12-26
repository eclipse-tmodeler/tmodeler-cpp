/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "../core/Json.h"

/** De quoi lire et changer un `Json` sans connaître nlohmann ; gardé de la v1.0.0. */
namespace ai::tambo::tmodeler::json_utils {

inline Json parse(const std::string& s) { Json j = Json::parse(s, nullptr, false); return j.is_discarded() ? Json() : j; }
inline std::string dump(const Json& j) { return j.dump(); }
inline std::string str(const Json& j, int indent = 0) { try { return j.dump(indent); } catch (const Json::exception&) { return {}; } }
inline std::string pretty(const Json& j, int indent = 4) { return j.dump(indent); }

inline bool isObject(const Json& j) { return j.is_object(); }
inline bool isArray(const Json& j) { return j.is_array(); }
inline bool isNull(const Json& j) { return j.is_null(); }
inline bool isString(const Json& j) { return j.is_string(); }
inline bool isBool(const Json& j) { return j.is_boolean(); }
inline bool isNumber(const Json& j) { return j.is_number(); }

inline std::size_t size(const Json& j) { return j.size(); }
inline bool empty(const Json& j) { return j.empty(); }
inline bool contains(const Json& j, const std::string& key) { return j.is_object() && j.contains(key); }
inline bool contains(const Json& j, const Json& value) { return j.is_array() && std::find(j.begin(), j.end(), value) != j.end(); }

inline Json get(const Json& j, const std::string& key) { return contains(j, key) ? j.at(key) : Json(); }
inline Json at(const Json& j, std::size_t index) { return j.is_array() && index < j.size() ? j.at(index) : Json(); }
inline void put(Json& j, const std::string& key, const Json& val) { if (!j.is_object()) j = Json::object(); j[key] = val; }
inline void add(Json& j, const Json& val) { if (!j.is_array()) j = Json::array(); j.push_back(val); }

inline std::vector<std::string> keys(const Json& j) {
    std::vector<std::string> r;
    if (j.is_object()) for (auto i = j.begin(); i != j.end(); ++i) r.push_back(i.key());
    return r;
}
inline std::vector<Json> values(const Json& j) {
    std::vector<Json> r;
    if (j.is_structured()) for (const Json& v : j) r.push_back(v);
    return r;
}

inline void remove(Json& j, const std::string& key) { if (j.is_object()) j.erase(key); }
inline void remove(Json& j, std::size_t index) { if (j.is_array() && index < j.size()) j.erase(index); }
inline void remove(Json& j, const Json& value) {
    if (!j.is_array()) return;
    const auto it = std::find(j.begin(), j.end(), value);
    if (it != j.end()) j.erase(it);
}
inline void merge(Json& j1, const Json& j2, bool /*overwrite*/ = true) { j1.merge_patch(j2); }

} // namespace ai::tambo::tmodeler::json_utils
