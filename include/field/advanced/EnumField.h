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

#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include "../base/TField.h"

/**
 * Les valeurs d'une énumération, écrites juste après elle : `enum class Role { GUEST, USER }; TM_ENUM(Role, Role::GUEST, Role::USER)`.
 * La base garde le nom (`GUEST`), jamais le rang : changer l'ordre ne change aucune donnée.
 */
#define TM_ENUM(E, ...) \
    inline const ::ai::tambo::tmodeler::Tenum<E>& tm_enum_(const E*) { \
        static const ::ai::tambo::tmodeler::Tenum<E> all({ __VA_ARGS__ }, #__VA_ARGS__); \
        return all; \
    }
/** La même chose pour une énumération écrite dans une classe. */
#define TM_ENUM_IN(E, ...) \
    friend const ::ai::tambo::tmodeler::Tenum<E>& tm_enum_(const E*) { \
        static const ::ai::tambo::tmodeler::Tenum<E> all({ __VA_ARGS__ }, #__VA_ARGS__); \
        return all; \
    }

namespace ai::tambo::tmodeler {

/** `Role::GUEST, Role::USER` : `GUEST`, `USER`. */
std::vector<std::string> enumNames(const char* text);

template <class E, class = void>
struct Tnamed : std::false_type {};
template <class E>
struct Tnamed<E, std::void_t<decltype(tm_enum_(std::declval<const E*>()))>> : std::true_type {};

/** Les valeurs d'une énumération, et le code de chacune. */
template <class E>
class Tenum {
public:
    Tenum(std::vector<E> values, const char* names) : _values(std::move(values)), _codes(enumNames(names)) {}
    /** Les mêmes valeurs, avec d'autres codes. */
    Tenum(const Tenum& all, const std::function<std::string(E)>& code) : _values(all._values) {
        for (const E& v : _values) _codes.push_back(code(v));
    }
    static const Tenum& of() {
        static_assert(Tnamed<E>::value, "TModeler : ecris TM_ENUM(Role, Role::A, Role::B) juste apres l'enum (TM_ENUM_IN s'il est dans une classe)");
        return tm_enum_(static_cast<const E*>(nullptr));
    }

    const std::vector<E>& values() const { return _values; }
    const std::vector<std::string>& codes() const { return _codes; }
    /** Vide pour une valeur que `TM_ENUM` ne cite pas. */
    std::string code(E v) const {
        for (std::size_t i = 0; i < _values.size(); i++) if (_values[i] == v) return _codes[i];
        return "";
    }
    std::optional<E> find(const std::string& code) const {
        for (std::size_t i = 0; i < _codes.size(); i++) if (_codes[i] == code) return _values[i];
        return std::nullopt;
    }

private:
    std::vector<E> _values;
    std::vector<std::string> _codes;
};

/**
 * Une valeur parmi une liste : `EnumField<Role> role;`. La colonne garde son code. Un code inconnu (écrit par une version plus
 * récente de l'application) reste dans la base, et le champ se lit comme absent.
 */
template <class E>
class EnumField : public TField<EnumField<E>, E> {
    using Base = TField<EnumField<E>, E>;

public:
    EnumField() : Base(TFtype::TEXT) {}
    /** Avec ses propres codes : `EnumField<Role> role{ [](Role r) { return shortName(r); } };`. */
    explicit EnumField(const std::function<std::string(E)>& code) : Base(TFtype::TEXT) { this->edit().more = std::make_shared<const Tenum<E>>(Tenum<E>::of(), code); }
    using Base::operator=;

    Tany column(const E& v) const { return Tany(codes().code(v)); }
    E fromColumn(const Tany& cell) const { return codes().find(cellText(cell)).value_or(E()); }
    void setValue(Tany v) override { this->_value = absent(v) || v.index() == 3 ? std::move(v) : Tany(cellText(v)); }
    using Base::exists;
    bool exists() const override {
        const Tany v = this->clearValue();
        return !absent(v) && codes().find(cellText(v)).has_value();
    }
    bool empty() const override { return !exists(); }
    /** Toutes les valeurs possibles, et leurs codes. */
    const Tenum<E>& codes() const {
        const auto& own = this->settings().more;
        return own ? *static_cast<const Tenum<E>*>(own.get()) : Tenum<E>::of();
    }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::EnumField;
}
