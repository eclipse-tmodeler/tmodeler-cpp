/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Tclass.h"

#include <cctype>

#include "core/TclassName.h"
#include "core/TobGb.h"
#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

Tclass::Tclass(std::type_index type) : _type(type) {}
Tclass::~Tclass() = default;

std::string Tclass::name() const {
    return _prototype ? className(typeid(*_prototype)) : "";
}

Tclass& Tclass::package(std::string v) {
    _package = std::move(v);
    return *this;
}

std::vector<const Tattr*> Tclass::getFields(bool includeSup) const {
    std::vector<const Tattr*> r;
    r.reserve(_attrs.size());
    for (const Tattr& a : _attrs) if (includeSup || !a.inherited()) r.push_back(&a);
    return r;
}

const Tattr* Tclass::getAttr(const std::string& name) const {
    const auto it = _byName.find(name);
    return it == _byName.end() ? nullptr : &_attrs[it->second];
}

const Tattr* Tclass::at(std::ptrdiff_t place) const {
    const auto it = _byPlace.find(place);
    return it == _byPlace.end() ? nullptr : &_attrs[it->second];
}

std::vector<std::string> Tclass::fieldsKeys() const {
    std::vector<std::string> r;
    r.reserve(_attrs.size());
    for (const Tattr& a : _attrs) r.push_back(a.name);
    return r;
}

std::vector<std::string> Tclass::geoFieldsKeys() const {
    std::vector<std::string> r;
    if (_hasGeo) for (const Tattr& a : _attrs) if (a.model().isGeo()) r.push_back(a.name);
    return r;
}

int Tclass::descendsFrom(const Tclass& parent) const {
    int n = 0;
    for (const Tclass* c = this; c; c = c->_super, n++) if (c->equals(parent)) return n;
    return -1;
}

const BaseField& Tattr::model() const { return of(_owner->prototype()); }

} // namespace ai::tambo::tmodeler
