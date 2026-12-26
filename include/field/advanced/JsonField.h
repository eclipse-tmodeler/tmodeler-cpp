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

#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../core/Json.h"
#include "../base/TField.h"

namespace ai::tambo::tmodeler {

/** Des données libres : `JsonField meta;`, `x.meta.put("color", "red")`. La colonne garde leur texte ; un texte illisible se lit comme `null`. */
class JsonField : public TField<JsonField, Json> {
public:
    JsonField() : TField(TFtype::TEXT) { _value = std::string("{}"); }
    using TField::operator=;
    JsonField& operator=(const Json& v) { set(v); return *this; }

    bool isJson() const override { return true; }
    Tany column(const Json& v) const;
    /** Un texte est du JSON déjà écrit. */
    Tany column(const std::string& text) const { return Tany(text); }
    Tany column(const char* text) const { return text ? Tany(std::string(text)) : Tany(); }
    Json fromColumn(const Tany& cell) const;
    void setValue(Tany v) override;
    /** Rien dedans : `{}`, `[]`, `null`, ou un texte illisible. */
    bool empty() const override;

    // ------------------------------------------------------------ tout le contenu
    Json get() const { return fromColumn(clearValue()); }
    Json json() const { return get(); }
    std::string str(int indent = 0) const;
    std::string pretty(int indent = 4) const { return get().dump(indent, ' ', false, Json::error_handler_t::replace); }
    bool isObject() const { return get().is_object(); }
    bool isArray() const { return get().is_array(); }
    bool isString() const { return get().is_string(); }
    bool isBool() const { return get().is_boolean(); }
    bool isNumber() const { return get().is_number(); }
    int size() const { return static_cast<int>(get().size()); }
    explicit operator bool() const { return !get().is_null(); }
    JsonField& resetAsObject() { setValue(Tany(std::string("{}"))); return *this; }
    JsonField& resetAsArray() { setValue(Tany(std::string("[]"))); return *this; }
    /** Vide le contenu ; une liste reste une liste. */
    void clear() override { if (isArray()) resetAsArray(); else resetAsObject(); }

    // ------------------------------------------------------------ un objet : { "clé": valeur }
    /** `null` si la clé n'y est pas. */
    Json get(const std::string& key) const;
    JsonField& put(const std::string& key, const Json& value);
    bool containsKey(const std::string& key) const;
    bool accept(const std::string& key) const { return containsKey(key); }
    JsonField& remove(const std::string& key);
    JsonField& remove(const char* key) { return remove(std::string(key)); }
    std::vector<std::string> keys() const;
    std::vector<Json> values() const;
    JsonField& merge(const JsonField& other);

    // ------------------------------------------------------------ une liste : [ a, b ]
    /** `null` hors de la liste. */
    Json get(int index) const;
    /** La même, d'un type précis : rien si ce n'est pas lui. */
    template <class T>
    std::optional<T> get(int index) const { return as<T>(get(index)); }
    template <class T>
    std::vector<T> asList() const {
        std::vector<T> r;
        const Json all = get();
        if (all.is_array()) for (const Json& v : all) if (auto t = as<T>(v)) r.push_back(*t);
        return r;
    }
    JsonField& add(const Json& value);
    JsonField& addAll(const std::vector<Json>& values);
    bool containsValue(const Json& value) const;
    bool contains(const Json& value) const { return containsValue(value); }
    JsonField& remove(int index);
    JsonField& remove(const Json& value);

    JsonField& operator+=(const Json& value) { return add(value); }
    JsonField& operator+=(std::initializer_list<std::pair<std::string, Json>> all) { for (const auto& [k, v] : all) put(k, v); return *this; }
    JsonField& operator+=(std::initializer_list<int> all) { for (int v : all) add(v); return *this; }

private:
    template <class T>
    static std::optional<T> as(const Json& v) {
        if constexpr (std::is_same_v<T, Json>) return v;
        else if constexpr (std::is_same_v<T, bool>) { if (v.is_boolean()) return v.get<bool>(); }
        else if constexpr (std::is_integral_v<T>) { if (v.is_number_integer()) return v.get<T>(); }
        else if constexpr (std::is_floating_point_v<T>) { if (v.is_number()) return v.get<T>(); }
        else if (v.is_string()) return T(v.get<std::string>());
        return std::nullopt;
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::JsonField;
}
