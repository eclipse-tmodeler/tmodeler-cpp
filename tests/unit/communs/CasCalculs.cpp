/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <stdexcept>

#include "Cahier.h"

namespace communs {

namespace {

/** Une valeur, ou l'objet d'un lien, en un mot. */
template <class V>
std::string vu(const std::optional<V>& v) { return v ? texte(*v) : "absent"; }
template <class V, std::enable_if_t<!std::is_base_of_v<TBaseModel, V>, int> = 0>
std::string vu(const V& v) { return texte(v); }
std::string vu(const Customer& v) { return v.isNull() ? "absent" : v.name.get(); }
std::string vu(const Product& v) { return v.isNull() ? "absent" : v.label.get(); }
std::string vu(const Shop& v) { return v.isNull() ? "absent" : v.name.get(); }

/** Une ligne par groupe : « groupe:valeur » ; [G] : la valeur du groupe, ou l'objet cité. */
template <class G, class V>
Textes vus(const Tcalc<V>& all) { return textes(all, [](auto& row) { return vu(row.template group<G>()) + ":" + vu(row.value); }); }

template <class L>
Textes vues(const L& all) { return textes(all, [](auto& v) { return vu(v); }); }

Ticket ticket(const std::string& lot, std::int64_t numero) { Ticket t; t.batch = lot; t.number = numero; return t; }
std::vector<Ticket> tickets(const std::string& lot, int combien) {
    std::vector<Ticket> all;
    for (int n = 1; n <= combien; n++) { all.push_back(ticket(lot, n)); all.back().save(); }
    return all;
}
template <class F>
Textes lus(const std::string& lot, F f) {
    Ticket t;
    return textes(Ticket::tms.with(t).lazy().filter(t.batch == lot).order(+t.number).build(), [&](auto& v) { return texte(v.number.get()) + ":" + f(v); });
}
std::string note(const Ticket& t) { return t.note.get(); }
std::string magasin(const Ticket& t) { return t.shop->name.get(); }

} // namespace

Cas calculs() {
    return {
        { "calc-somme", [] { return Textes{ vu(Order::tms.calc([](auto& o) { return o.total.sum(); }).value()) }; } },
        { "calc-par-client", [] { return vus<Customer>(Order::tms.calc([](auto& s, auto& o) { s.group = o.customer; return o.total.sum(); })); } },
        { "calc-meilleurs-clients", [] { return vus<Customer>(Order::tms.calc([](auto& s, auto& o) { s.group = o.customer; s.order = -o.total.sum(); s.size = 2; return o.total.sum(); })); } },
        { "calc-page-de-groupes", [] { return vus<Customer>(Order::tms.calc([](auto& s, auto& o) { s.group = o.customer; s.order = -o.total.sum(); s.skip = 1; s.size = 1; return o.total.sum(); })); } },
        { "calc-groupes-gardes", [] { return vus<Customer>(Order::tms.calc([](auto& s, auto& o) { s.filter = o.total.sum() > 30.0; s.group = o.customer; return o.total.sum(); })); } },
        { "calc-filtre-et-groupes", [] { return vus<Customer>(Order::tms.calc([](auto& s, auto& o) { s.filter = o.paid == true && o.total.sum() > 30.0; s.group = o.customer; return o.total.sum(); })); } },
        { "calc-moyenne", [] { return Textes{ vu(Order::tms.calc([](auto& s, auto& o) { s.filter = o.total > 15.0; return o.total.avg(); }).value()) }; } },
        { "calc-somme-entiere", [] { return Textes{ vu(Product::tms.calc([](auto& p) { return p.price.sum(); }).value()) }; } },
        { "calc-de-rien", [] {
            return Textes{
                vu(Order::tms.calc([](auto& s, auto& o) { s.filter = o.total > 99.0; return o.total.sum(); }).value()),
                vu(Order::tms.calc([](auto& s, auto& o) { s.filter = o.total > 99.0; return o._id.count(); }).value()),
                std::to_string(Order::tms.calc([](auto& s, auto& o) { s.filter = o.total > 99.0; s.group = o.customer; return o.total.sum(); }).size()) + " groupe",
            };
        } },
        { "calc-nombre-par-groupe", [] { return vus<Kind>(Order::tms.calc([](auto& s, auto& o) { s.group = o.kind; return o._id.count(); })); } },
        { "calc-par-booleen", [] { return vus<bool>(Order::tms.calc([](auto& s, auto& o) { s.group = o.paid; return o.total.sum(); })); } },
        { "calc-par-date", [] { return vus<LocalDateTime>(Order::tms.calc([](auto& s, auto& o) { s.group = o.at; s.size = 3; return o.total.sum(); })); } },
        { "calc-groupe-absent", [] { return vus<Product>(Order::tms.calc([](auto& s, auto& o) { s.group = o.product; return o.total.sum(); })); } },
        { "calc-combien", [] { return Textes{ vu(Order::tms.calc([](auto& o) { return o.product.count(); }).value()), vu(Order::tms.calc([](auto& o) { return o.customer.countDistinct(); }).value()) }; } },
        { "calc-min-max", [] {
            return Textes{
                vu(Product::tms.calc([](auto& p) { return p.price.min(); }).value()), vu(Product::tms.calc([](auto& p) { return p.price.max(); }).value()),
                vu(Order::tms.calc([](auto& o) { return o.at.min(); }).value()), vu(Order::tms.calc([](auto& o) { return o.at.max(); }).value()),
                vu(Customer::tms.calc([](auto& c) { return c.name.min(); }).value()), vu(Customer::tms.calc([](auto& c) { return c.name.max(); }).value()),
            };
        } },
        { "calc-fusion", [] { return vus<std::string>(Order::tms.calc(Customer::tms, [](auto& s, auto& o, auto& c) { s.group = c.city; return o.total.sum(); })); } },
        { "calc-fusion-trois", [] { return Textes{ vu(Order::tms.calc(Product::tms, Customer::tms, [](auto& s, auto&, auto& p, auto& c) { s.filter = c.city == "Douala"; return p.price.sum(); }).value()) }; } },
        { "calc-objet-deux-ecritures", [] {
            Shop s;
            s.name = "Akwa";
            s.save();
            Ticket un = ticket("deux", 1), deux = ticket("deux", 2);
            un.shop = s;
            un.save();
            s.id = 70;
            s.save();
            deux.shop = s;
            deux.save();
            return joint({
                vus<Shop>(Ticket::tms.calc([](auto& s, auto& t) { s.filter = t.batch == "deux"; s.group = t.shop; return t.number.sum(); })),
                { vu(Ticket::tms.calc([](auto& s, auto& t) { s.filter = t.batch == "deux"; return t.shop.countDistinct(); }).value()) },
                vues(Ticket::tms.distinct([](auto& s, auto& t) { s.filter = t.batch == "deux"; return t.shop; })),
            });
        } },
        { "calc-objet-pas-la", [] {
            Shop s;
            s.name = "Bonapriso";
            s.save();
            Ticket un = ticket("loin", 1), deux = ticket("loin", 2), trois;
            un.shop = s;
            un.save();
            deux.save();
            trois.parse(R"({"batch":"loin","number":5,"shop":999})");
            trois.save();
            return joint({
                vus<Shop>(Ticket::tms.calc([](auto& s, auto& t) { s.filter = t.batch == "loin"; s.group = t.shop; return t.number.sum(); })),
                vues(Ticket::tms.distinct([](auto& s, auto& t) { s.filter = t.batch == "loin"; return t.shop; })),
            });
        } },
        { "calc-sans-calcul", [] { return refus(Order::tms, [] { Order::tms.calc([](auto& o) { return o.total; }); }); } },
        { "calc-pas-un-nombre", [] {
            return joint({ refus(Order::tms, [] { Order::tms.calc([](auto& o) { return o.note.sum(); }); }), refus(Order::tms, [] { Order::tms.calc([](auto& o) { return o.paid.avg(); }); }) });
        } },
        { "calc-lien-le-plus-grand", [] { return refus(Order::tms, [] { Order::tms.calc([](auto& o) { return o.customer.max(); }); }); } },
        { "calc-tri-sans-groupe", [] { return refus(Order::tms, [] { Order::tms.calc([](auto& s, auto& o) { s.order = -o.total; return o.total.sum(); }); }); } },
        { "calc-variable-d-ailleurs", [] { const Order ailleurs = commande(1); return refus(Order::tms, [&] { Order::tms.calc([&](auto&) { return ailleurs.total.sum(); }); }); } },
        { "compte", [] { return Textes{ vu(Order::tms.count()), vu(Order::tms.count([](auto& o) { return o.total > 15.0; })), vu(Order::tms.count([](auto& o) { return o.total > 99.0; })) }; } },
        { "compte-fusion", [] { return Textes{ vu(Order::tms.count(Product::tms, [](auto&, auto& p) { return p.price > 100; })), vu(Customer::tms.count(Order::tms)) }; } },
        { "compte-par-groupe", [] { return refus(Order::tms, [] { Order::tms.count([](auto& s, auto& o) { s.group = o.customer; }); }); } },
        { "valeurs-differentes", [] { return vues(Customer::tms.distinct([](auto& c) { return c.city; })); } },
        { "valeurs-differentes-objets", [] { return vues(Order::tms.distinct([](auto& o) { return o.customer; })); } },
        { "valeurs-differentes-sans-absent", [] { return vues(Order::tms.distinct([](auto& s, auto& o) { s.order = -o.at; return o.at; })); } },
        { "valeurs-differentes-fusion", [] { return vues(Order::tms.distinct(Customer::tms, [](auto& s, auto& o, auto& c) { s.filter = o.paid == false; return c.city; })); } },
        { "intervalle", [] { return joint({ commandes([](auto& o) { return o.total.between(20.0, 30.0); }), produits([](auto& p) { return p.price.between(50, 700); }) }); } },
        { "intervalle-dates", [] { return commandes([](auto& o) { return o.at.between(jour(2), jour(3)); }); } },
        { "intervalle-hors", [] { return joint({ commandes([](auto& o) { return !o.total.between(20.0, 30.0); }), commandes([](auto& o) { return !o.at.between(jour(2), jour(3)); }) }); } },
        { "modifier-par-filtre", [] {
            tickets("maj", 4);
            const int n = Ticket::tms.update([](auto& t) { return t.batch == "maj" && t.number.between(2, 3); }, [](auto& t) { t.note = "vu"; });
            return joint({ { std::to_string(n) + " modifiés" }, lus("maj", note) });
        } },
        { "modifier-par-filtre-liens", [] {
            const Poet eva = poesie("Aube");
            const int n = Poem::tms.update([](auto& p) { return p.title == "Aube"; }, [](auto& p) { p.title = "Aube claire"; });
            return joint({ { std::to_string(n) + " modifié" }, poemes("Aube claire"), citants(eva) });
        } },
        { "modifier-toutes", [] {
            for (const char* code : { "a", "b", "c" }) { Coupon c; c.code = code; c.save(); }
            const int n = Coupon::tms.update([](auto&) { return Tx(); }, [](auto& c) { c.left = 0; });
            return joint({ { std::to_string(n) + " modifiés" }, textes(Coupon::tms.all(), [](auto& c) { return c.code.get() + ":" + texte(c.left.get()); }) });
        } },
        { "modifier-refuse", [] {
            tickets("non", 3);
            return joint({ refus(Ticket::tms, [] { Ticket::tms.update([](auto& t) { return t.batch == "non"; }, [](auto& t) { t.number -= 2; }); }), lus("non", note) });
        } },
        { "supprimer-par-filtre", [] {
            tickets("sup", 4);
            const int n = Ticket::tms.del([](auto& t) { return t.batch == "sup" && t.number > 2; });
            return joint({ { std::to_string(n) + " supprimés" }, lus("sup", note) });
        } },
        { "tout-ou-rien", [] {
            Shop s;
            s.name = "Bali";
            const bool fait = atomic([&] {
                s.save();
                for (int n = 1; n <= 2; n++) { Ticket t = ticket("tout", n); t.shop = s; t.save(); }
            });
            return joint({ { texte(fait) }, lus("tout", magasin) });
        } },
        { "tout-ou-rien-refuse", [] {
            Shop s;
            s.name = "Bassa";
            std::vector<Ticket> tous = { ticket("rien", 1), ticket("rien", -1) };
            const auto essai = [&] { return refus(Ticket::tms, [&] { atomic([&] { s.save(); for (Ticket& t : tous) { t.shop = s; t.save(); } }); }); };
            const auto lues = [] { return lus("rien", magasin); };
            const Textes avant = joint({ essai(), lues(), { std::to_string(Shop::tms.count([](auto& x) { return x.name == "Bassa"; })) + " magasin" } });
            tous[1].number = 2;
            return joint({ avant, essai(), lues() });
        } },
        { "tout-ou-rien-rattrape", [] {
            const Textes r = refus(Ticket::tms, [] {
                atomic([] {
                    Ticket un = ticket("pris", 1), faux = ticket("pris", -1);
                    un.save();
                    try { faux.save(); } catch (const std::exception&) {}
                });
            });
            return joint({ r, { std::to_string(Ticket::tms.count([](auto& t) { return t.batch == "pris"; })) + " ticket" } });
        } },
        { "tout-ou-rien-suppression", [] {
            std::vector<Ticket> deux = tickets("la", 2);
            Ticket &a = deux[0], &b = deux[1];
            a.id = 71;
            a.save();
            const Textes r = refus(Ticket::tms, [&] { atomic([&] { a.del(); b.del(); Ticket t = ticket("la", -1); t.save(); }); });
            return joint({ r, lus("la", [](const Ticket& t) { return texte(t.onActionDelete()); }), { texte(a.onActionDelete()) } });
        } },
        { "tout-ou-rien-erreur", [] {
            const Textes r = refus(Ticket::tms, [] { atomic([] { Ticket t = ticket("stop", 1); t.save(); throw std::runtime_error("arrêt"); }); });
            return joint({ r, { std::to_string(Ticket::tms.count([](auto& t) { return t.batch == "stop"; })) + " ticket" } });
        } },
    };
}

} // namespace communs
