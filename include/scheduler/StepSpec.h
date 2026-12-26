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

#include <vector>

#include "../field/base/BaseField.h"

namespace ai::tambo::tmodeler {

/** Le champ d'une variable : son adresse, et sa description, qui reste vraie quand la variable n'est plus là. */
struct Tcite { const BaseField* field = nullptr; const Tattr* attr = nullptr; };

/** Retient de quels champs on parle, pas ce qu'ils valent : `s.group = o.customer`, `s.on = l.sender && l.receiver`. */
template <class F>
class Tcited {
public:
    Tcited& operator=(const F& f) {
        _all.clear();
        for (const BaseField* one : static_cast<const Tfields&>(f).parts()) _all.push_back({ one, one->attr() });
        return *this;
    }
    const std::vector<Tcite>& all() const { return _all; }
    bool empty() const { return _all.empty(); }

private:
    std::vector<Tcite> _all;
};

/**
 * Les réglages d'une étape de [TFlowX], d'une fusion, d'un calcul : ce que reçoit leur bloc avant les variables, s'il le demande.
 *
 *     Order::tms.merge(Product::tms, [](auto& s, auto& o, auto& p) { s.order = -o._id; s.size = 25; return p.price > 100; });
 */
struct StepSpec {
    /** Plusieurs critères : `s.order = +o.note && -o.total`. Dans une fusion, il trie la liste après ceux des étapes d'avant. */
    Tx order;
    /** Une ligne par valeur de ce champ. */
    Tcited<BaseField> group;
    /** Passe les premières lignes. */
    int skip = 0;
    /**
     * Dans une étape `merge` de [TFlowX] : pas plus de tant d'objets pour chaque ligne, les premiers dans l'ordre de cette étape
     * (les plus récents si elle n'en dit pas). Le dernier message de chaque conversation :
     *     .from(Conversation::tms).merge(Message::tms, [](auto& s, auto& m) { s.order = -m.createdAt; s.size = 1; })
     * En une fois (`Order::tms.merge(Product::tms, …)`) : pas plus de tant de lignes en tout.
     */
    int size = 0;
    /** Dans une fusion : le lien à prendre quand il y en a plusieurs. `s.on = l.receiver`, ou `s.on = l.sender && l.receiver` pour deux modèles ajoutés. */
    Tcited<Tfields> on;

    std::vector<Tx> orders() const;
};

} // namespace ai::tambo::tmodeler
