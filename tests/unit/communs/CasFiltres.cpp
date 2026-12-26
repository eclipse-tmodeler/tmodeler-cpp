/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "Cahier.h"

namespace communs {

namespace {

/** `C1:Riz` : une commande et son produit, une ligne par ligne de la fusion. */
Textes paires(const Tlist<Order, Product>& all) { return textes(all, [](auto& v) { return std::get<Order>(v).ref.get() + ":" + dit(std::get<Product>(v).label); }); }

} // namespace

Cas filtres() {
    return {
        { "texte-egal-nom-de-colonne", [] { return clients([](auto& c) { return c.name == "city"; }); } },
        { "texte-avec-guillemets", [] { return clients([](auto& c) { return c.name == "Le \"Grand\" Paul"; }); } },
        { "texte-avec-apostrophe", [] { return clients([](auto& c) { return c.name == "L'Etoile"; }); } },
        { "texte-avec-barre-oblique", [] { return clients([](auto& c) { return c.name == "Éva \\ Zoé"; }); } },
        { "texte-piege-sql", [] { return clients([](auto& c) { return c.name == "x' OR '1'='1"; }); } },
        { "texte-different", [] { return clients([](auto& c) { return c.name != "city"; }); } },
        { "texte-parmi", [] { return clients([](auto& c) { return c.city.into({ "Douala", "Kribi" }); }); } },
        { "texte-parmi-apostrophe", [] { return clients([](auto& c) { return c.city.into({ "N'Djamena" }); }); } },
        { "texte-hors-de", [] { return clients([](auto& c) { return c.city.outOf({ "Douala", "Kribi" }); }); } },
        { "nombre-parmi", [] { return produits([](auto& p) { return p.price.into({ 50, 700 }); }); } },
        { "parmi-liste-vide", [] { return produits([](auto& p) { return p.price.into(std::vector<int>()); }); } },
        { "hors-de-liste-vide", [] { return produits([](auto& p) { return p.price.outOf(std::vector<int>()); }); } },
        { "texte-comme-debut", [] { return clients([](auto& c) { return c.name.like("Al%"); }); } },
        { "texte-comme-minuscules", [] { return clients([](auto& c) { return c.name.like("al%"); }); } },
        { "texte-comme-un-caractere", [] { return clients([](auto& c) { return c.name.like("_lice"); }); } },
        { "plus-grand", [] { return commandes([](auto& o) { return o.total > 20.0; }); } },
        { "plus-grand-ou-egal", [] { return commandes([](auto& o) { return o.total >= 20.0; }); } },
        { "plus-petit", [] { return commandes([](auto& o) { return o.total < 20.0; }); } },
        { "plus-petit-ou-egal", [] { return commandes([](auto& o) { return o.total <= 20.0; }); } },
        { "nombre-different", [] { return commandes([](auto& o) { return o.total != 20.0; }); } },
        { "et-ou", [] { return commandes([](auto& o) { return (o.total > 15.0 && o.paid == true) || o.note == "a"; }); } },
        { "non", [] { return commandes([](auto& o) { return !(o.note == "a"); }); } },
        { "absent", [] { return commandes([](auto& o) { return o.product == nullptr; }); } },
        { "present", [] { return commandes([](auto& o) { return o.product != nullptr; }); } },
        { "vrai", [] { return commandes([](auto& o) { return o.paid == true; }); } },
        { "faux", [] { return commandes([](auto& o) { return o.paid == false; }); } },
        { "date-apres", [] { return commandes([](auto& o) { return o.at > jour(2); }); } },
        { "date-entre", [] { return commandes([](auto& o) { return o.at >= jour(2) && o.at < jour(5); }); } },
        { "enumeration", [] { return commandes([](auto& o) { return o.kind == Kind::WEB; }); } },
        { "enumeration-parmi", [] { return commandes([](auto& o) { return o.kind.into({ Kind::WEB }); }); } },
        { "deux-champs-plus-petit", [] { return produits([](auto& p) { return p.price < p.cost; }); } },
        { "deux-champs-egaux", [] { return produits([](auto& p) { return p.price == p.cost; }); } },
        { "lien-serveur", [] { const Customer a = client(501); return commandes([&](auto& o) { return o.customer == a; }); } },
        { "lien-local", [] { const Product p = produitLocal(); return commandes([&](auto& o) { return o.product == p; }); } },
        { "lien-parmi", [] { const Product r = produit(901), p = produitLocal(); return commandes([&](auto& o) { return o.product.into({ r, p }); }); } },
        { "lien-different", [] { const Customer a = client(501); return commandes([&](auto& o) { return o.customer != a; }); } },
        { "liste-contient-serveur", [] { const Product r = produit(901); return paniers([&](auto& b) { return b.products.contains(r); }); } },
        { "liste-contient-local", [] { const Product p = produitLocal(); return paniers([&](auto& b) { return b.products.contains(p); }); } },
        { "liste-ne-contient-pas", [] { const Product r = produit(901); return paniers([&](auto& b) { return b.products.notContains(r); }); } },
        { "liste-vide", [] { return paniers([](auto& b) { return b.products.isEmpty(); }); } },
        { "liste-non-vide", [] { return paniers([](auto& b) { return b.products.isNotEmpty(); }); } },
        { "liste-enumeration-contient", [] { return paniers([](auto& b) { return b.kinds.contains(Kind::WEB); }); } },
        { "vrai-relu", [] { return textes(Order::tms.all(), [](auto& o) { return texte(o.paid.get()); }); } },
        { "modele-parmi", [] { const Order a = commande(1), b = commande(5); return commandes([&](auto& o) { return o.into({ a, b }); }); } },
        { "modele-parmi-vide", [] { return commandes([](auto& o) { return o.into({}); }); } },
        { "modele-egal", [] { const Order b = commande(5); return commandes([&](auto& o) { return o.eq(b); }); } },
        { "tri-2-criteres", [] { Order o; return textes(Order::tms.with(o).lazy().filter().order(+o.note, -o.total).build(), [](auto& v) { return v.ref.get(); }); } },
        { "tri-decroissant-puis-cle", [] { Order o; return textes(Order::tms.with(o).lazy().filter().order(-o.total, +o._id).build(), [](auto& v) { return v.ref.get(); }); } },
        { "tri-valeurs-absentes", [] { Order o; return textes(Order::tms.with(o).lazy().filter().order(+o.at).build(), [](auto& v) { return v.ref.get(); }); } },
        { "tri-texte", [] { Customer c; return textes(Customer::tms.with(c).lazy().filter().order(+c.name).build(), [](auto& v) { return v.name.get(); }); } },
        { "ordre-sans-tri", [] { const Product m = produit(902), r = produit(901), p = produitLocal(); Order o;
            return textes(Order::tms.with(o).lazy().filter(o.product.into({ m, p, r })).build(), [](auto& v) { return v.ref.get(); }); } },
        { "page", [] { Order o; return textes(Order::tms.with(o).lazy().filter().order(+o._id).sub(2, 2).build(), [](auto& v) { return v.ref.get(); }); } },
        { "groupe-somme", [] { Order o; return textes(Order::tms.with(o).lazy().group(o.customer).filter(o.total.sum() > 45.0).build(), [](auto& v) { return cle(v.customer); }); } },
        { "groupe-deux-conditions", [] { Order o;
            return textes(Order::tms.with(o).lazy().group(o.customer).filter(o.total.sum() > 15.0).filter(o._id.count() > 1).build(), [](auto& v) { return cle(v.customer); }); } },
        { "groupe-moyenne", [] { Order o;
            return textes(Order::tms.with(o).lazy().group(o.customer).filter(o.total.avg() < 25.0).order(+o.customer).build(), [](auto& v) { return cle(v.customer); }); } },
        { "groupe-valeurs-differentes", [] { Order o; return textes(Order::tms.with(o).lazy().group(o.customer).filter(o.note.countDistinct() > 1).build(), [](auto& v) { return cle(v.customer); }); } },
        { "calcul-sans-marque", [] { return commandes([](auto& o) { o.total.sum(); return o.total > 20.0; }); } },
        // `o.product == p` lie deux variables, objets du serveur et objets locaux à la fois : la question précise lesquels.
        { "fusion-a-la-main", [] { Order o; Product p; return paires(Order::tms.with<Product>(o, p).lazy().merge(o.product == p).filter(p.id != nullptr && p.price > 100).order(+o._id).build()); } },
        { "fusion-a-la-main-locale", [] { Order o; Product p; return paires(Order::tms.with<Product>(o, p).lazy().merge(o.product == p).filter(p.id == nullptr && p.price > 100).order(+o._id).build()); } },
        { "fusion-apres-filtre", [] { Order o; Product p;
            Order::tms.with(o).lazy().filter(o.product != nullptr).build();
            return paires(Order::tms.with<Product>(o, p).lazy().merge(o.product == p && p.id != nullptr).order(+o._id).build()); } },
        { "fusion-premier-usage", [] { Owner a; a.id = 5; a.name = "Ana"; a.save(); Pet rex; rex.name = "Rex"; rex.owner = a; rex.save();
            Pet t; Owner o; return textes(Pet::tms.with<Owner>(t, o).lazy().merge(t.owner == o).build(), [](auto& v) { return std::get<Pet>(v).name.get() + ":" + dit(std::get<Owner>(v).name); }); } },
        { "fusion-gauche-a-la-main", [] { Order o; Product p; return paires(Order::tms.with<Product>(o, p).lazy().mergeLeft(o.product == p && p.id != nullptr).order(+o._id).build()); } },
        { "lire-par-id-et-par-cle", [] { return Textes{ dit(Product::tms.getById(904).label), dit(Product::tms.get(Cahier::objet<Product>(3)._id).label), dit(Product::tms.getById(3).label) }; } },
        { "premier-et-dernier", [] { return Textes{ Order::tms.first().ref, Order::tms.last().ref }; } },
    };
}

} // namespace communs
