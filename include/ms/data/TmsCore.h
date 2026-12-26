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

#include <memory>
#include <mutex>
#include <string>
#include "../../core/Treflector.h"
#include "TmsRules.h"

namespace ai::tambo::tmodeler {

class TModelCallback;
class Ttable;
struct Tcontent;

/**
 * Ce qui est noté une seule fois pour toute une classe, quel que soit le nombre de ses gestionnaires (`X::tms`, `Tms<X>()`) :
 * ses règles, ses abonnés, et ce que TModeler prépare pour la lire et l'écrire vite.
 */
class TmsCore {
public:
    explicit TmsCore(Tclass& (*klass)()) : _klass(klass) {}
    TmsCore(const TmsCore&) = delete;
    TmsCore& operator=(const TmsCore&) = delete;

    Tclass& klass() const { return _klass(); }
    const std::string& table() { return klass().modelName(); }
    TmsRules rules;

    /** Ses colonnes, telles qu'une lecture les demande ; et les deux lectures d'un seul objet. */
    struct Shape { std::string columns, byKey, byId; std::shared_ptr<const Tcontent> content; };
    const Shape& shape();
    /** Les mêmes colonnes, quand la requête donne à la table le nom [name]. */
    static std::string columns(const Tclass& c, const std::string& name);

    /** Ceux qui se sont abonnés par `onSave`, `onCreate`… ; `nullptr` : personne. */
    std::shared_ptr<TModelCallback> callbacks() const;
    std::shared_ptr<TModelCallback> callbacks(bool create);

private:
    Tclass& (*const _klass)();
    std::once_flag _once;
    Shape _shape;
    mutable std::mutex _lock;
    std::shared_ptr<TModelCallback> _callbacks;
};

/** Le relevé de la classe [T] : créé au premier usage, gardé jusqu'à la fin du programme. */
template <class T>
TmsCore& tmsCore() {
    static TmsCore* core = new TmsCore(&Treflector::of<T>);
    return *core;
}

} // namespace ai::tambo::tmodeler
