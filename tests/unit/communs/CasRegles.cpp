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

/** « erreur » si l'écriture est refusée, rien sinon. */
template <class F>
Textes erreur(const TmsGb& tms, F f) { return garde(tms, f).empty() ? Textes() : Textes{ "erreur" }; }

Service service(std::int64_t id) {
    Service s = Service::tms.getById(id);
    if (!s.isNull()) return s;
    Service neuf;
    neuf.id = id;
    neuf.name = "service " + std::to_string(id);
    neuf.save();
    return neuf;
}

template <class F>
std::string offre(F f) { const std::string r = garde(Offer::tms, [&] { Offer o; f(o); o.save(); }); return r.empty() ? "enregistré" : r; }

std::string supprime(Service& s) { return garde(Service::tms, [&] { Service::tms.del(true, s); }); }

std::string employe(const std::string& nom, const char* ville) { return garde(Employee::tms, [&] { Employee e; e.name = nom; if (ville) e.city = ville; e.save(); }); }

Textes sansVides(const Textes& all) { Textes r; for (const auto& v : all) if (!v.empty()) r.push_back(v); return r; }

} // namespace

Cas regles() {
    return {
        { "unique-refuse", [] { const auto un = [] { Agency a; a.code = "DLA"; a.save(); };
            return joint({ erreur(Agency::tms, un), erreur(Agency::tms, un), textes(Agency::tms.all(), [](auto& a) { return a.code.get(); }) }); } },
        { "non-vide-refuse", [] { return joint({ erreur(Named::tms, [] { Named n; n.age = 3; n.save(); }), { texte(Named::tms.all().size()) } }); } },
        { "lot-du-serveur", [] { Airport().save([](auto& a) { a.id = 1; a.code = "DLA"; });
            std::vector<Airport> lot(3);
            lot[0].id = 2; lot[0].code = "YDE"; lot[1].id = 3; lot[1].code = "DLA"; lot[2].id = 4; lot[2].code = "KBI";
            garde(Airport::tms, [&] { Airport::tms.save(true, lot); });
            return textes(Airport::tms.all(), [](auto& a) { return a.code.get(); }); } },
        { "supprime-en-cascade", [] { Service a = service(11), b = service(12); Worker eva, ben; eva.name = "Eva"; eva.service = a; eva.save(); ben.name = "Ben"; ben.service = b; ben.save();
            supprime(a); return textes(Worker::tms.all(), [](auto& w) { return w.name.get(); }); } },
        { "supprime-et-vide", [] { Service a = service(11), b = service(12); Contract un, deux; un.title = "contrat 1"; un.service = a; un.save(); deux.title = "contrat 2"; deux.service = b; deux.save();
            supprime(a); return textes(Contract::tms.all(), [](auto& c) { return c.title.get() + ":" + cle(c.service); }); } },
        { "supprime-interdit", [] { Service a = service(13); Lease bail; bail.title = "bail"; bail.service = a; bail.save();
            return joint({ erreur(Service::tms, [&] { a.del(); }), { Service::tms.getById(13).isNull() ? "supprimé" : dit(Service::tms.getById(13).id) } }); } },
        { "regle-sur-un-champ", [] { return Textes{ offre([](auto& o) { o.price = -5; }) }; } },
        { "regle-avec-ou", [] { return Textes{ offre([](auto& o) { o.currency = "USD"; }) }; } },
        { "regle-sur-deux-champs", [] { return Textes{ offre([](auto& o) { o.start = jour(10); o.end = jour(9); }) }; } },
        { "regle-valeur-absente", [] { return Textes{ offre([](auto& o) { o.start = jour(10); }) }; } },
        { "regle-tout-est-bon", [] { return Textes{ offre([](auto& o) { o.price = 10; o.start = jour(10); o.end = jour(12); }) }; } },
        { "regle-nommee-rien-ecrit", [] { const std::string r = garde(Person::tms, [] { Person p; p.age = 12; p.save(); }); Person().save([](auto& p) { p.age = 20; });
            return joint({ { r }, textes(Person::tms.all(), [](auto& p) { return dit(p.age); }) }); } },
        { "regle-toutes-les-raisons", [] { return Textes{ offre([](auto& o) { o.price = -5; o.start = jour(10); o.end = jour(9); }) }; } },
        { "regle-en-modifiant", [] { Offer o; o.price = 10; o.save(); const std::string r = garde(Offer::tms, [&] { o.price = -1; o.save(); }); return Textes{ r, dit(Offer::tms.get(o._id).price) }; } },
        { "regle-modification-partielle", [] { Offer o; o.start = jour(10); o.end = jour(12); o.save();
            return Textes{ garde(Offer::tms, [&] { Offer p; p._id = o._id; p.end = jour(5); p.save(); }) }; } },
        { "regle-du-serveur", [] { Offer o; o.id = 70; o.price = -7; garde(Offer::tms, [&] { Offer::tms.save(true, o); }); return Textes{ dit(Offer::tms.getById(70).price) }; } },
        { "unique-a-plusieurs", [] {
            const Textes r = sansVides({ employe("Eva", "Douala"), employe("Eva", "Yaoundé"), employe("Ben", "Douala"), employe("Eva", nullptr), employe("Eva", nullptr), employe("Eva", "Douala") });
            return joint({ r, textes(Employee::tms.all(), [](auto& e) { return e.name.get() + ":" + dit(e.city); }) }); } },
        { "unique-en-modifiant", [] { Badge a, b; a.code = "A"; b.code = "B"; a.save(); b.save(); const int n = a.save(); const std::string r = garde(Badge::tms, [&] { b.code = "A"; b.save(); });
            return Textes{ texte(n), r, dit(Badge::tms.get(a._id).code), dit(Badge::tms.get(b._id).code) }; } },
        { "unique-dans-un-lot", [] { const auto avant = Badge::tms.all().size(); std::vector<Badge> lot(3); lot[0].code = "C"; lot[1].code = "D"; lot[2].code = "C";
            const std::string r = garde(Badge::tms, [&] { Badge::tms.save(lot); }); return Textes{ r, texte(Badge::tms.all().size() - avant) }; } },
        { "id-du-serveur-en-double", [] { Company().save([](auto& c) { c.id = 40; c.name = "un"; }); const Textes r = erreur(Company::tms, [] { Company c; c.id = 40; c.name = "deux"; c.save(); });
            return joint({ r, { texte(Company::tms.all().filter([](auto& c) { return c.id.get() == 40; }).size()) } }); } },
        { "supprime-sur-deux-niveaux", [] { Company s, t; s.id = 41; s.name = "Societe 41"; t.id = 42; t.name = "Societe 42"; Company::tms.save(s, t);
            Team a, b; a.id = 1; a.name = "Equipe A"; a.company = s; b.id = 2; b.name = "Equipe B"; b.company = t; Team::tms.save(a, b);
            Member eva, zoe; eva.name = "Eva"; eva.team = a; zoe.name = "Zoe"; zoe.team = b; Member::tms.save(eva, zoe);
            garde(Company::tms, [&] { Company::tms.del(true, s); });
            return joint({ textes(Team::tms.all(), [](auto& v) { return v.name.get(); }), textes(Member::tms.all(), [](auto& v) { return v.name.get(); }) }); } },
        { "supprime-objets-locaux", [] { Service a, b; a.name = "local 1"; b.name = "local 2"; Worker::tms.clear(); Service::tms.save(a, b);
            Worker eva, ben; eva.name = "Eva"; eva.service = a; ben.name = "Ben"; ben.service = b; Worker::tms.save(eva, ben);
            garde(Service::tms, [&] { a.del(); }); return textes(Worker::tms.all(), [](auto& w) { return w.name.get(); }); } },
        { "supprime-du-serveur", [] { Service a = service(15); Lease bail; bail.title = "bail"; bail.service = a; bail.save();
            return joint({ sansVides({ supprime(a) }), { Service::tms.getById(15).isNull() ? "supprimé" : "15" } }); } },
    };
}

} // namespace communs
