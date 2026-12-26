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

Theme theme(const std::string& l) { Theme t; t.label = l; t.save(); return t; }

template <class F>
Poem premier(F f) { Poem p; return Poem::tms.with(p).lazy().filter(f(p)).build()[0]; }
Poem poeme(const std::string& titre) { return premier([&](auto& p) { return p.title == titre; }); }

/** Ce poème et son poète lus par une fusion : sans les thèmes de l'un, ni ceux qui citent l'autre. */
std::pair<Poem, Poet> legers(const std::string& titre) {
    const auto all = Poem::tms.merge(Poet::tms, [&](auto& p, auto&) { return p.title == titre; });
    return { std::get<Poem>(all.at(0)), std::get<Poet>(all.at(0)) };
}

/** Le serveur rend cet objet avec son id : ce que TBridge fait de sa réponse. */
template <class T>
void idRecu(const T& o, std::int64_t id) {
    const T connu = T::tms.get(o._id);
    T rendu;
    rendu.parse(connu.data());
    rendu.id = id;
    rendu._state = connu._state;
    rendu.linkers = connu.linkers;
    T::tms.save(true, rendu);
    rendu.notifyLinks();
}

void ecrit(const std::string& titre, const Poet& poete) { Poem p; p.title = titre; p.poet = poete; p.save(); }

std::string cle(const Poem& p) {
    Textes ids;
    for (const std::int64_t k : p.themes.ids()) if (k > 0) ids.push_back(std::to_string(k));
    return p.title.get() + " " + std::to_string(p.poet.dep()) + " [" + colle(ids, ", ") + "]";
}

} // namespace

Poet poesie(const std::string& titre) {
    Poet eva;
    eva.name = "Eva";
    eva.age = 40;
    const std::vector<Theme> themes = { theme("nuit"), theme("mer") };
    eva.save();
    Poem p;
    p.title = titre;
    p.poet = eva;
    p.themes = themes;
    p.save();
    return eva;
}

Textes poemes(const std::string& titre) {
    const Poem p = poeme(titre);
    return { p.title.get() + ":" + dit(p.poet->name) + ":" + colle(textes(p.themes, [](auto& t) { return t.label.get(); }), ",") };
}

Textes citants(const Poet& e) {
    const Poet lu = Poet::tms.get(e._id);
    return { "cité par " + colle(textes(lu.linkers, [](auto& l) { return Poem::tms.get(l.fk).title.get(); }), ",") };
}

Cas liens() {
    return {
        { "lien-apres-fusion", [] { const Poet eva = poesie("Aube"); auto [p, _] = legers("Aube"); p.title = "Aurore"; p.save(); return joint({ poemes("Aurore"), citants(eva) }); } },
        { "liste-legere-ajout", [] { poesie("Port"); auto [p, _] = legers("Port"); p.themes.add(theme("vent")); p.save(); return poemes("Port"); } },
        { "liste-legere-retrait", [] { poesie("Quai"); auto [p, _] = legers("Quai"); p.themes.remove(Poem::tms.get(p._id).themes[0]); p.save(); return poemes("Quai"); } },
        { "deux-copies-citees", [] {
            const Poet eva = poesie("Un"), a = legers("Un").second, b = legers("Un").second;
            ecrit("Deux", a);
            ecrit("Trois", b);
            return citants(eva);
        } },
        { "enregistrer-encore", [] { const Poet eva = poesie("Encore"); auto [p, _] = legers("Encore"); p.save(); p.save(); return citants(eva); } },
        { "lien-par-id-seul", [] {
            Poet eva = poesie("Seul");
            eva.id = 640;
            eva.save();
            Poet seul;
            seul.id = 640;
            ecrit("Autre", seul);
            const Poet lu = Poet::tms.getById(640);
            return joint({ poemes("Autre"), { lu.name.get() + " " + texte(lu.age.get()) }, citants(eva) });
        } },
        { "id-recu-du-serveur", [] {
            const Poet eva = poesie("Recu");
            ecrit("Suite", eva);
            idRecu(eva, 650);
            idRecu(poeme("Recu").themes[1], 31);
            return joint({ { cle(poeme("Recu")), cle(poeme("Suite")) }, citants(eva) });
        } },
    };
}

} // namespace communs
