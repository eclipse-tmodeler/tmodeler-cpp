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
#include <string>
#include <vector>

#include "../operation/Tx.h"

namespace ai::tambo::tmodeler {

class BaseField;

/**
 * Une règle, écrite comme un filtre ordinaire : `IntField().check([](auto& v) { return v >= 0; })`,
 * `Tms<Booking>().check([](auto& b) { return b.end > b.start; })`. [make] reçoit le champ ou l'objet, et rend la condition ;
 * une condition vide : rien à vérifier cette fois. [name] : vide si on ne lui en donne pas.
 */
struct Trule {
    std::string name;
    std::function<Tx(void* subject)> make;
};

/** Un ou plusieurs champs pris ensemble : `Tms<Employee>().unique([](auto& e) { return e.name && e.city; })`. */
class Tfields {
public:
    virtual ~Tfields() = default;
    virtual std::vector<const BaseField*> parts() const = 0;
};

class Tgroup : public Tfields {
public:
    explicit Tgroup(std::vector<const BaseField*> all) : _all(std::move(all)) {}
    std::vector<const BaseField*> parts() const override { return _all; }
    friend Tgroup operator&&(Tgroup a, const BaseField& b) { a._all.push_back(&b); return a; }
    /** Vrai si toutes ces valeurs sont vraies : `if (task.done && task.paid)` garde son sens ordinaire. */
    operator bool() const;

private:
    std::vector<const BaseField*> _all;
};

} // namespace ai::tambo::tmodeler
