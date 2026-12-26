/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <future>

#include <scheduler/TFlowX.h>
#include "Cahier.h"

namespace communs {

namespace {

std::string nom(const Customer& v) { return dit(v.name); }
std::string nom(const Product& v) { return dit(v.label); }
std::string nom(const Order& v) { return dit(v.ref); }
std::string nom(const Letter& v) { return dit(v.title); }
std::string nom(const Contact& v) { return dit(v.name); }

/** Une ligne de fusion en un mot : le nom de chaque objet, « absent » s'il n'y en a pas. */
template <class... Ts>
Textes lues(const Tlist<Ts...>& all) {
    Textes r;
    for (const auto& row : all) std::apply([&](const Ts&... o) { r.push_back(colle({ nom(o)... }, ":")); }, row);
    return r;
}

std::string nom(const Room& v) { return dit(v.name); }
std::string nom(const Post& v) { return dit(v.text); }
std::string nom(const TBaseModel& v) {
    if (auto* o = dynamic_cast<const Customer*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Product*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Order*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Letter*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Contact*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Room*>(&v)) return nom(*o);
    if (auto* o = dynamic_cast<const Post*>(&v)) return nom(*o);
    return "absent";
}
Textes lues(const std::vector<TFlowX::Row>& all) { return textes(all, [](auto& row) { return colle(textes(row.items(), [](auto& o) { return nom(*o); }), ":"); }); }

/** Une page d'un TFlowX, attendue ; vide quand tout est déjà chargé. */
std::vector<TFlowX::Row> page(TFlowX f) {
    if (f.isComplete.value()) return {};
    std::promise<std::vector<TFlowX::Row>> fini;
    f.load(nullptr, [&](const std::vector<TFlowX::Row>& all) { fini.set_value(all); }, [&](const std::exception& e) { fini.set_exception(std::make_exception_ptr(std::runtime_error(e.what()))); });
    return fini.get_future().get();
}

/** Quatre salons : deux connus du serveur, un pas encore envoyé, un vide. Une seule fois. */
void salons() {
    if (!Room::tms.isEmpty()) return;
    const auto salon = [](std::int64_t id, const std::string& nom) { Room r; if (id) r.id = id; r.name = nom; r.save(); return r; };
    const Room a = salon(1, "Famille"), b = salon(2, "Travail"), c = salon(0, "Locale");
    salon(4, "Vide");
    const auto ecrit = [](const Room& r, const std::string& texte, int rang) { Post p; p.room = r; p.text = texte; p.rank = rang; p.save(); };
    ecrit(a, "Salut", 1);
    ecrit(a, "A demain", 3);
    ecrit(b, "Reunion", 2);
    ecrit(b, "Reunion bis", 2);
    ecrit(c, "Brouillon", 4);
    ecrit(a, "Vieux message retrouvé", 0);
}

/** Eva dirige Ben, qui dirige Zoé ; deux lettres. Une seule fois. */
void courrier() {
    if (!Contact::tms.isEmpty()) return;
    Contact eva, ben, zoe;
    eva.id = 1; eva.name = "Eva"; eva.save();
    ben.id = 2; ben.name = "Ben"; ben.boss = eva; ben.save();
    zoe.name = "Zoé"; zoe.boss = ben; zoe.save();
    Letter un, deux;
    un.id = 1; un.title = "lettre 1"; un.sender = eva; un.receiver = ben; un.save();
    deux.title = "lettre 2"; deux.sender = zoe; deux.save();
}

} // namespace

Cas fusion() {
    return {
        { "fusion-trois-modeles", [] { return lues(Order::tms.merge(Product::tms, Customer::tms, [](auto& s, auto& o, auto& p, auto& c) { s.order = -o._id; s.size = 25; return p.price > 100 && c.city == "Douala"; })); } },
        { "fusion-sans-partenaire", [] { return lues(Order::tms.merge(Product::tms, [](auto& s, auto& o, auto&) { s.order = -o._id; })); } },
        { "fusion-les-2-dernieres", [] { return lues(Order::tms.merge(Product::tms, [](auto& s, auto& o, auto& p) { s.order = -o._id; s.size = 2; return p.price > 100; })); } },
        { "fusion-autre-sens", [] { return lues(Customer::tms.merge(Order::tms)); } },
        { "fusion-de-proche-en-proche", [] { return lues(Product::tms.merge(Order::tms, Customer::tms)); } },
        { "fusion-tri-autre-modele", [] { return lues(Order::tms.merge(Product::tms, [](auto& s, auto&, auto& p) { s.order = -p.price; })); } },
        { "fusion-tri-2-criteres", [] { return lues(Order::tms.merge(Customer::tms, [](auto& s, auto& o, auto& c) { s.order = +c.city && -o.total; })); } },
        { "fusion-page", [] { return lues(Order::tms.merge(Product::tms, [](auto& s, auto& o, auto& p) { s.order = +o._id; s.skip = 1; s.size = 2; return p.price > 0; })); } },
        { "fusion-sans-produit", [] { return lues(Order::tms.merge(Product::tms, [](auto&, auto& p) { return p._id == nullptr; })); } },
        { "fusion-non", [] { return lues(Order::tms.merge(Product::tms, [](auto&, auto& p) { return !(p.price > 100); })); } },
        { "fusion-ou", [] { return lues(Order::tms.merge(Product::tms, [](auto& o, auto& p) { return p.price > 800 || o.total > 25.0; })); } },
        { "fusion-champs-de-deux-modeles", [] { return lues(Order::tms.merge(Product::tms, [](auto& o, auto& p) { return o.total > p.cost; })); } },
        { "fusion-groupe", [] {
            const auto all = Order::tms.merge(Customer::tms, [](auto& s, auto& o, auto&) { s.group = o.customer; s.order = -o.total.sum(); return o.total.sum() > 30.0; });
            return textes(all, [](auto& row) { return nom(std::get<Customer>(row)); });
        } },
        { "fusion-lien-ambigu", [] { courrier(); return refus(Letter::tms, [] { Letter::tms.merge(Contact::tms); }); } },
        { "fusion-lien-choisi", [] { courrier(); return lues(Letter::tms.merge(Contact::tms, [](auto& s, auto& l, auto&) { s.on = l.receiver; })); } },
        { "fusion-deux-liens", [] { courrier(); return lues(Letter::tms.merge(Contact::tms, Contact::tms, [](auto& s, auto& l, auto&, auto&) { s.on = l.sender && l.receiver; })); } },
        { "fusion-avec-soi-meme", [] { courrier(); return lues(Contact::tms.merge(Contact::tms, [](auto& s, auto& c, auto&) { s.on = c.boss; })); } },
        { "fusion-avec-soi-meme-ambigue", [] { return refus(Contact::tms, [] { Contact::tms.merge(Contact::tms); }); } },
        { "fusion-trois-niveaux", [] { courrier(); return lues(Contact::tms.merge(Contact::tms, Contact::tms, [](auto& s, auto&, auto& b, auto& c) { s.on = b.boss && c.boss; })); } },
        { "fusion-aucun-lien", [] { return refus(Customer::tms, [] { Customer::tms.merge(Product::tms); }); } },
        { "fusion-par-une-liste", [] { return refus(Basket::tms, [] { Basket::tms.merge(Product::tms); }); } },
        { "fusion-variable-d-ailleurs", [] { const Order ailleurs = commande(1); return refus(Order::tms, [&] { Order::tms.merge(Product::tms, [&](auto&, auto&) { return ailleurs.total > 10.0; }); }); } },
        { "flux-fusion", [] {
            return lues(page(TFlowX(25).from(Order::tms, [](auto& s, auto& o) { s.order = -o._id; }).merge(Product::tms, [](auto& p) { return p.price > 100; }).merge(Customer::tms, [](auto& c) { return c.city == "Douala"; })));
        } },
        { "flux-fusion-pages", [] {
            TFlowX f(3);
            f.from(Customer::tms).merge(Order::tms);
            Textes r;
            for (int i = 0; i < 4; i++) r.push_back(colle(lues(page(f)), ", "));
            return r;
        } },
        { "flux-then-puis-fusion", [] { return lues(page(TFlowX(9).from(Customer::tms).then<Customer>(Order::tms, [](auto& o, auto& c) { return o.customer == c; }).merge(Product::tms))); } },
        { "flux-then-choisi-par-la-fusion", [] { return lues(page(TFlowX(9).from(Customer::tms).then<Customer>(Order::tms, [](auto& o, auto& c) { return o.customer == c; }).merge(Product::tms, [](auto& p) { return p.price > 100; }))); } },
        { "flux-lien-choisi", [] { courrier(); return lues(page(TFlowX(9).from(Letter::tms, [](auto& s, auto& l) { s.on = l.sender; }).merge(Contact::tms))); } },
        { "dernier-de-chaque", [] { salons(); return lues(page(TFlowX(9).from(Room::tms).merge(Post::tms, [](auto& s, auto& m) { s.order = -m.rank; s.size = 1; }))); } },
        { "dernier-de-chaque-sans-tri", [] { salons(); return lues(page(TFlowX(9).from(Room::tms).merge(Post::tms, [](auto& s, auto&) { s.size = 1; }))); } },
        { "premier-de-chaque", [] { salons(); return lues(page(TFlowX(9).from(Room::tms, [](auto& s, auto& r) { s.order = +r._id; }).merge(Post::tms, [](auto& s, auto& m) { s.order = +m.rank; s.size = 1; }))); } },
        { "deux-derniers-de-chaque", [] { salons(); return lues(page(TFlowX(9).from(Room::tms, [](auto& s, auto& r) { s.order = +r._id; }).merge(Post::tms, [](auto& s, auto& m) { s.order = -m.rank; s.size = 2; }))); } },
        { "avant-dernier-de-chaque", [] { salons(); return lues(page(TFlowX(9).from(Room::tms).merge(Post::tms, [](auto& s, auto& m) { s.order = -m.rank; s.size = 1; s.skip = 1; }))); } },
        { "dernier-de-chaque-filtre", [] { salons(); return lues(page(TFlowX(9).from(Room::tms).merge(Post::tms, [](auto& s, auto& m) { s.order = -m.rank; s.size = 1; return m.rank < 3; }))); } },
        { "fusion-on-sans-lien", [] { return refus(Order::tms, [] { Order::tms.merge(Product::tms, [](auto& s, auto& o, auto&) { s.on = o.note; }); }); } },
    };
}

} // namespace communs
