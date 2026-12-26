/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <algorithm>
#include <sstream>

#include "Cahier.h"

namespace communs {

namespace {

/** Une table comme une ancienne version l'a laissée : les colonnes de base et celles données. */
void ancienne(TBaseModel&& m, const std::string& colonnes) {
    Cahier::base()->executeSQL("CREATE TABLE " + m.clazz().modelName() + " (_id INTEGER PRIMARY KEY AUTOINCREMENT, id INTEGER UNIQUE, meta TEXT, state INTEGER, _state INTEGER, linkers TEXT, " + colonnes + ")");
}

template <class F>
std::int64_t memo(F f) { Memo m; f(m); m.save(); return m._id; }

/** Colonnes qui ont un index posé par TModeler, dans l'ordre alphabétique. */
Textes index(TBaseModel&& m) {
    std::stringstream lignes(Cahier::base()->executeQuery("SELECT sql AS s FROM sqlite_master WHERE type = 'index' AND sql IS NOT NULL AND tbl_name = '" + m.clazz().modelName() + "'"));
    Textes r;
    for (std::string l; std::getline(lignes, l);) {
        const auto from = l.rfind('('), to = l.rfind(')');
        if (from != std::string::npos && to != std::string::npos) r.push_back(l.substr(from + 1, to - from - 1));
    }
    std::sort(r.begin(), r.end());
    return r;
}

} // namespace

Cas tables() {
    return {
        { "premier-objet-defaut", [] { First().save([](auto& f) { f.name = "Riz"; f.price = 50; }); First().save();
            return textes(First::tms.all(), [](auto& f) { return dit(f.name) + ":" + dit(f.price); }); } },
        { "premier-objet-du-serveur", [] { Second().save([](auto& s) { s.id = 77; s.name = "du serveur"; }); Second().save([](auto& s) { s.name = "créé ici"; });
            return textes(Second::tms.all(), [](auto& s) { return dit(s.name) + ":" + dit(s.id); }); } },
        { "base-ancienne-defaut-faux", [] { ancienne(OldTable(), "name TEXT DEFAULT 'Riz'"); OldTable().save(); return textes(OldTable::tms.all(), [](auto& o) { return dit(o.name); }); } },
        { "filtre-sur-defaut", [] { Priced().save([](auto& p) { p.name = "avec prix"; p.price = 3; }); Priced().save([](auto& p) { p.name = "sans prix"; });
            return textes(Priced::tms.filter([](auto& p) { return p.price == 7; }), [](auto& p) { return p.name.get(); }); } },
        { "check-seul", [] { Ruled().save([](auto& r) { r.age = 7; }); return textes(Ruled::tms.all(), [](auto& r) { return dit(r.age); }); } },
        { "index-declare", [] { Indexed().save([](auto& i) { i.name = "a"; i.nick = "b"; }); return textes(Indexed::tms.all(), [](auto& i) { return dit(i.name) + ":" + dit(i.nick); }); } },
        { "defaut-avec-apostrophe", [] { Quoted().save(); return textes(Quoted::tms.all(), [](auto& q) { return dit(q.text); }); } },
        { "colonne-ajoutee", [] { ancienne(Grown(), "before TEXT"); Cahier::base()->executeSQL("INSERT INTO " + Grown().clazz().modelName() + " (before) VALUES ('avant')");
            Grown().save([](auto& g) { g.before = "apres"; g.added = "neuf"; g.count = 5; });
            return textes(Grown::tms.all(), [](auto& g) { return dit(g.before) + ":" + dit(g.added) + ":" + dit(g.count); }); } },
        { "aller-retour-texte", [] { const auto k = memo([](auto& m) { m.text = "Il a dit \"c'est l'été\" \\ fin\nligne 2 😀"; }); return Textes{ dit(Memo::tms.get(k).text) }; } },
        { "grand-nombre", [] { memo([](auto& m) { m.number = 5000000000; }); return textes(Memo::tms.filter([](auto& m) { return m.number == 5000000000; }), [](auto& m) { return dit(m.number); }); } },
        { "adresse-mail", [] { memo([](auto& m) { m.text = "a.b@tambo.test"; }); return textes(Memo::tms.filter([](auto& m) { return m.text == "a.b@tambo.test"; }), [](auto& m) { return dit(m.text); }); } },
        { "champ-jamais-rempli", [] { const auto k = memo([](auto& m) { m.number = 1; }); return Textes{ dit(Memo().text), dit(Memo::tms.get(k).at) }; } },
    };
}

Cas vitesse() {
    return {
        { "un-save-une-ecriture", [] { Tag().save([](auto& t) { t.label = "préparation"; }); Sheet().save([](auto& s) { s.title = "préparation"; });
            Tag t; t.label = "neuf"; Sheet s; s.title = "avec un lien";
            return Textes{ texte(Cahier::ecritures([&] { t.save(); })), texte(Cahier::ecritures([&] { s.tag = t; s.save(); })), texte(Cahier::ecritures([&] { t.label = "changé"; t.save(); })) }; } },
        { "index-sur-les-liens", [] { return index(Order()); } },
        { "index-demande", [] { Indexed().save([](auto& i) { i.name = "c"; i.nick = "d"; }); return index(Indexed()); } },
    };
}

} // namespace communs
