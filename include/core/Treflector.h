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

#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <vector>

#include "Tclass.h"

namespace ai::tambo::tmodeler {

class TBaseModel;

/**
 * Le relevé des champs créés pendant qu'on construit le premier objet d'une classe : c'est lui qui voit un champ
 * que `TM_SCHEMA` a oublié. Il dit aussi quel champ un bloc a rendu (`distinct([](auto& c) { return c.city; })` en rend une copie).
 * Hors de ces moments, un champ qui naît ne coûte qu'un test.
 */
class Treleve {
public:
    struct Seen { const char* begin; std::size_t size; const std::type_info* type; const void* from; };

    Treleve();
    ~Treleve();
    Treleve(const Treleve&) = delete;
    Treleve& operator=(const Treleve&) = delete;

    /** Appelé par chaque champ à sa naissance ; [from] : celui dont il est la copie. */
    static void note(const void* field, std::size_t size, const std::type_info& type, const void* from);
    /** Le champ dont [field] est une copie, même copié plusieurs fois ; lui-même s'il n'en est pas une. */
    const void* origin(const void* field) const;
    void stop();
    const std::vector<Seen>& seen() const { return _seen; }

private:
    std::vector<Seen> _seen;
    Treleve* _before = nullptr;
    bool _open = true;
};

/**
 * Le réflecteur : la seule porte pour connaître une classe. Il construit un premier objet, demande à `TM_SCHEMA` la liste
 * de ses champs, note la place de chacun, et vérifie qu'aucun n'est oublié. Il ne le fait qu'une fois par classe.
 */
class Treflector {
public:
    /** La classe [T]. */
    template <class T>
    static Tclass& of() {
        static Tclass& c = *read<T>();
        return c;
    }

    /** Donne à chaque champ de cet objet son nom (une seule fois par objet), et rend sa classe. */
    static Tclass& bind(Tclass& c, TobGb& o);

private:
    template <class T>
    static Tclass* read();
    /** Range les champs annoncés par `TM_SCHEMA`, et refuse une classe dont un champ est oublié ou cité deux fois. */
    static void seal(Tclass& c, std::unique_ptr<TobGb> prototype, const char* begin, std::size_t size, const Treleve& releve);

    /** Seul un modèle a un `tms` ; une classe sans table (`Tob`) n'écrit pas `TM_MANAGER`. */
    template <class T>
    static TmsGb* manager() {
        if constexpr (std::is_base_of_v<TBaseModel, T> && T::TM_managed) return &T::tms;
        else return nullptr;
    }
};

template <class T>
Tclass* Treflector::read() {
    static_assert(std::is_default_constructible_v<T>, "TModeler : cette classe doit pouvoir etre creee sans argument");
    static_assert(std::is_same_v<typename T::TM_self, T>, "TModeler : cette classe n'a pas son propre TM_SCHEMA");
    auto c = std::make_unique<Tclass>(typeid(T));
    Treleve releve;
    auto first = std::make_unique<T>();
    releve.stop();
    T* o = first.get();
    o->tm_schema_(*c);
    c->_creator = [] { return std::static_pointer_cast<TobGb>(std::make_shared<T>()); };
    c->_manager = manager<T>();
    seal(*c, std::unique_ptr<TobGb>(std::move(first)), reinterpret_cast<const char*>(o), sizeof(T), releve);
    return c.release();
}

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Treflector;
}
