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
#include <string>
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

class BaseField;
class Tclass;
class TobGb;

/** Ce que `TF(name)` écrit dans `TM_SCHEMA` : le nom d'un champ, et le champ lui-même. */
struct Tentry {
    std::string first;
    BaseField* second = nullptr;
    bool ignored = false;

    /** `TM_IGNORE(name)` : ce champ n'est volontairement ni enregistré, ni envoyé. */
    Tentry ignore() && { ignored = true; return std::move(*this); }
};

/**
 * Un champ d'une classe : son nom, et sa place dans l'objet. Un seul pour tous les objets de la classe.
 * C'est `Tclass` qui les garde, et `Treflector` qui les lit : toute information sur un champ passe par ici.
 */
class Tattr {
public:
    std::string name;

    /** La classe qui le possède : la dernière de la famille, même quand le champ vient d'une classe mère. */
    const Tclass& owner() const { return *_owner; }
    /** Le champ, dans cet objet. */
    BaseField& of(TobGb& o) const { return *reinterpret_cast<BaseField*>(reinterpret_cast<char*>(&o) + _place); }
    const BaseField& of(const TobGb& o) const { return *reinterpret_cast<const BaseField*>(reinterpret_cast<const char*>(&o) + _place); }
    /** L'objet qui porte ce champ. */
    const TobGb& object(const BaseField& f) const { return *reinterpret_cast<const TobGb*>(reinterpret_cast<const char*>(&f) - _place); }
    /** Le champ tel que la classe l'a écrit : son type, ses contraintes, ses règles, sa valeur par défaut. */
    const BaseField& model() const;
    /** Sa place, comptée depuis le début de la partie `TobGb` de l'objet. */
    std::ptrdiff_t place() const { return _place; }
    /** Il vient d'une classe mère. */
    bool inherited() const { return _inherited; }

private:
    friend class Tclass;
    friend class Treflector;
    const Tclass* _owner = nullptr;
    std::ptrdiff_t _place = 0;
    bool _inherited = false;
};

using AttrList = std::vector<Tattr>;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::AttrList;
    using ::ai::tambo::tmodeler::Tattr;
}
