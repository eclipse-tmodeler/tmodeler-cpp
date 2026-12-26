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

#include "Tob.h"

namespace ai::tambo::tmodeler {
template <class... Ts>
class Tms;
}

/** La classe mère, dans `TM_SCHEMA_EXPLICIT` : `TMSuper(Tob)`, `TMSuper(Person)`. */
#define TMSuper(T) &(T::clazz())
#define TM_super(T) &(T::clazz())
#define TModelSuper &(TModel::clazz())

/** Ce que `TM_SCHEMA` écrit dans une classe, sans `tms` : pour les classes de base de TModeler. */
#define TM_SCHEMA_BASE(SUPERCLASS, CLASSNAME, PACKAGE, ...) \
public: \
    using TM_self = CLASSNAME; \
    static constexpr bool TM_managed = false; \
    ::ai::tambo::tmodeler::Tclass& clazz() override { \
        return ::ai::tambo::tmodeler::Treflector::bind(::ai::tambo::tmodeler::Treflector::of<CLASSNAME>(), *this); \
    } \
    const ::ai::tambo::tmodeler::Tclass& clazz() const { return const_cast<CLASSNAME*>(this)->clazz(); } \
    void tm_schema_(::ai::tambo::tmodeler::Tclass& tm_class_) { tm_class_.super(SUPERCLASS).package(PACKAGE).fields(__VA_ARGS__); }

/** Comme [TM_SCHEMA], en choisissant la classe mère : `TM_SCHEMA_EXPLICIT(TMSuper(Person), Employee, "models.users", TF(salary))`. */
#define TM_SCHEMA_EXPLICIT(SUPERCLASS, CLASSNAME, PACKAGE, ...) \
public: \
    using TM_self = CLASSNAME; \
    static constexpr bool TM_managed = true; \
    static ::ai::tambo::tmodeler::Tms<CLASSNAME> tms; \
    ::ai::tambo::tmodeler::Tclass& clazz() override { \
        return ::ai::tambo::tmodeler::Treflector::bind(::ai::tambo::tmodeler::Treflector::of<CLASSNAME>(), *this); \
    } \
    const ::ai::tambo::tmodeler::Tclass& clazz() const { return const_cast<CLASSNAME*>(this)->clazz(); } \
    void tm_schema_(::ai::tambo::tmodeler::Tclass& tm_class_) { tm_class_.super(SUPERCLASS).package(PACKAGE).fields(__VA_ARGS__); }

/**
 * Décrit un modèle, dans sa classe : `TM_SCHEMA(Product, "models.shops", TF(name), TF(price))`.
 * Chaque champ de la classe doit y être ; `TM_IGNORE(champ)` pour celui qui ne doit être ni enregistré, ni envoyé.
 */
#define TM_SCHEMA(CLASSNAME, PACKAGE, ...) TM_SCHEMA_EXPLICIT(TModelSuper, CLASSNAME, PACKAGE, __VA_ARGS__)

/** Crée `Product::tms`, une seule fois, dans un fichier `.cpp`. */
#define TM_MANAGER(CLASSNAME) ::ai::tambo::tmodeler::Tms<CLASSNAME> CLASSNAME::tms;

/** Change la façon dont les objets de cette classe s'écrivent en JSON, et se relisent : `TM_SERIAL(MonSerial())`. */
#define TM_SERIAL(SERIAL_EXPR) \
public: \
    ::ai::tambo::tmodeler::Tserial& serial() override { \
        static auto tm_serial_ = SERIAL_EXPR; \
        return tm_serial_; \
    }
