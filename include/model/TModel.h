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

#include <string>

#include "field/TFields.hpp"
#include "ms/Tms.h"
#include "model/TMserializer.h"


#define TMClass ::ai::tambo::tmodeler::Tclass::with(*this)
#define TModelSuper &(TModel::clazz())
#define TMSuper(T) &(T::clazz())
#define TM_super(T) &(T::clazz())

#define TM_SCHEMA(CLASSNAME, PACKAGE, ...) \
private: \
    ::ai::tambo::tmodeler::Tclass _class = TMClass; \
public: \
    static ::ai::tambo::tmodeler::Tms<CLASSNAME> tms; \
    ::ai::tambo::tmodeler::Tclass& clazz() override { \
        return _class.super(TModelSuper).package(PACKAGE).fields(__VA_ARGS__); \
    }

#define TM_MANAGER(CLASSNAME) \
    ::ai::tambo::tmodeler::Tms<CLASSNAME> CLASSNAME::tms;

#define TM_SCHEMA_EXPLICIT(SUPERCLASS, CLASSNAME, PACKAGE, ...) \
private: \
    ::ai::tambo::tmodeler::Tclass _class = TMClass; \
public: \
    static ::ai::tambo::tmodeler::Tms<CLASSNAME> tms; \
    ::ai::tambo::tmodeler::Tclass& clazz() override { \
        return _class.super(SUPERCLASS).package(PACKAGE).fields(__VA_ARGS__); \
    }

#define TM_SERIAL(SERIAL_EXPR) \
protected: \
    ::ai::tambo::tmodeler::TMserial _serializer = SERIAL_EXPR; \
public: \
    ::ai::tambo::tmodeler::Tserial& serial() override { \
        return _serializer; \
    }






namespace ai::tambo::tmodeler {

template <typename T>
class TModel : public Tob{
    TM_SCHEMA_EXPLICIT(TMSuper(Tob), T, "", TF(id), TF(_id), TF(meta))
    TM_SERIAL(TMserial())

    Tms<T> _tms;

    IntField id;
    IntField _id = init<IntField>().primaryKey().autoIncrement().notNull();
    JsonField meta = init<JsonField>();

    virtual const IntField& key() const{ return _id; }
    virtual IntField& key() { return _id; }
    virtual std::string keyName() { return TF(_id).first;}

    int save();
    int create();
    int update();
    int del();

    void clone();
    void reset();

    virtual bool isCreated();
    virtual bool saveOnLinking();

    virtual bool isNull();
    virtual void null(bool v);
    virtual bool empty();


    bool operator==(const TModel<T>& v) const{
        if (key().empty() || v.key().empty())
        {
            return false;
        }
        return key().get() == v.key().get();
    }

    bool operator==(const int k) const {
        if (key().empty())
        {
            return false;
        }
        return key().get() == k;
    }
private:
    bool _null = false;
};

} // namespace ai::tambo::tmodeler

// Packages alignés sur TModeler Kotlin (ai.tambo.tmodeler.*) : même chemin qu'en Kotlin, ex. ai::tambo::tmodeler::model::TModel
namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TModel;
}
