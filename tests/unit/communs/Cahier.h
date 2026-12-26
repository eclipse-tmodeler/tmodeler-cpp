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
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <db/Tdb.h>
#include <scheduler/TGate.h>
#include "Modeles.h"

/**
 * Joue le cahier d'essais commun `tests-communs/cas.json` : mêmes données, mêmes questions, mêmes réponses pour Kotlin et pour C++.
 * Le code de chaque cas est dans `Cas*.cpp`, un fichier par chapitre.
 */
namespace communs {

using Textes = std::vector<std::string>;
/** Le code de chaque cas : son nom, et ce qu'il rend. */
using Cas = std::vector<std::pair<std::string, std::function<Textes()>>>;

Cas filtres();
Cas tables();
Cas vitesse();
Cas regles();
Cas liens();
Cas fusion();
Cas calculs();

class Cahier {
public:
    /** Joue tous les cas. [faits] = chapitres terminés, où aucun cas ne doit être faux. Rend les échecs. */
    static Textes joue(const std::set<std::string>& faits);
    static std::shared_ptr<Tdb> base();
    /** Les objets des données, dans l'ordre du fichier : `objet<Product>(3)` = le 3e produit. */
    template <class M>
    static M& objet(int rang) { return static_cast<M&>(*objets()[M().clazz().name()].at(static_cast<std::size_t>(rang - 1))); }
    /** Nombre d'écritures disque (COMMIT) faites par la base pendant [f]. */
    static int ecritures(const std::function<void()>& f);

private:
    static std::map<std::string, std::vector<std::shared_ptr<TBaseModel>>>& objets();
    static void charge();
};

// ---------------------------------------------------------------- petites aides

inline LocalDateTime jour(int j) { return { 2026, 12, j, 8, 0 }; }

inline std::string texte(const std::string& v) { return v; }
inline std::string texte(const char* v) { return v; }
inline std::string texte(bool v) { return v ? "true" : "false"; }
inline std::string texte(const LocalDateTime& v) { return v.toString(); }
inline std::string texte(Kind v) { return Tenum<Kind>::of().code(v); }
template <class V, std::enable_if_t<std::is_arithmetic_v<V> && !std::is_same_v<V, bool>, int> = 0>
std::string texte(V v) {
    if constexpr (std::is_floating_point_v<V>) return cellText(Tany(static_cast<double>(v)));
    else return std::to_string(v);
}

/** La valeur d'un champ, ou « absent ». */
template <class F>
std::string dit(const F& champ) { return champ.exists() ? texte(champ.get()) : "absent"; }
/** La clé signée d'un lien, ou « absent ». */
inline std::string cle(const ModelFieldGb& lien) { return lien.dep() == 0 ? "absent" : std::to_string(lien.dep()); }

/** Un texte par objet de cette liste. */
template <class L, class F>
Textes textes(const L& liste, F f) {
    Textes r;
    for (const auto& v : liste) r.push_back(f(v));
    return r;
}
/** L'un après l'autre : entre accolades, le C++ les calcule dans l'ordre écrit. */
inline Textes joint(std::initializer_list<Textes> all) {
    Textes r;
    for (const Textes& one : all) r.insert(r.end(), one.begin(), one.end());
    return r;
}
std::string colle(const Textes& all, const std::string& entre);

template <class F>
Textes clients(F f) { Customer c; return textes(Customer::tms.with(c).lazy().filter(f(c)).order(+c._id).build(), [](auto& v) { return v.name.get(); }); }
template <class F>
Textes produits(F f) { Product p; return textes(Product::tms.with(p).lazy().filter(f(p)).order(+p._id).build(), [](auto& v) { return v.label.get(); }); }
template <class F>
Textes commandes(F f) { Order o; return textes(Order::tms.with(o).lazy().filter(f(o)).order(+o._id).build(), [](auto& v) { return v.ref.get(); }); }
template <class F>
Textes paniers(F f) { Basket b; return textes(Basket::tms.with(b).lazy().filter(f(b)).order(+b._id).build(), [](auto& v) { return v.ref.get(); }); }

inline Order commande(int rang) { return Order::tms.get(Cahier::objet<Order>(rang)._id); }
inline Customer client(std::int64_t id) { return Customer::tms.getById(id); }
inline Product produit(std::int64_t id) { return Product::tms.getById(id); }
inline Product produitLocal() { return Product::tms.get(Cahier::objet<Product>(3)._id); }

/** Eva, 40 ans, et un poème d'elle sur la nuit et la mer. */
Poet poesie(const std::string& titre);
/** Le poème qui a ce titre, en un mot : « titre:poète:thèmes ». */
Textes poemes(const std::string& titre);
/** Les poèmes notés sur ce poète, tels que la base les connaît. */
Textes citants(const Poet& e);

/** Le message reçu dans `onError`, ou rien. */
template <class F>
std::string garde(const TmsGb& tms, F f) {
    std::string erreur;
    TGate::dataAwait(tms, [&](const std::exception& e) { erreur = e.what(); }, [&] { f(); });
    return erreur;
}
/** Le refus, avec sa raison. */
template <class F>
Textes refus(const TmsGb& tms, F f) {
    std::string r = garde(tms, f);
    // Le cahier est écrit comme en Kotlin : la valeur du champ `total` s'y lit `total_`, ici `total.get()`.
    if (const auto at = r.find(".get()"); at != std::string::npos) r.replace(at, 6, "_");
    return { r.empty() ? "accepté" : r };
}

} // namespace communs
