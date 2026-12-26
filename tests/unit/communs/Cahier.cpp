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

#include <fstream>
#include <iostream>
#include <sstream>

#include <gtest/gtest.h>

#include <core/Log.h>
#include <modeler/TModeler.h>
#include "support/Moteur.h"
#include "support/TestApp.h"

namespace communs {

namespace {

essais::Moteur* moteur = nullptr;
std::shared_ptr<Tdb> laBase;

Json lu() {
    std::ifstream f(TMODELER_CAS, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return Json::parse(s.str());
}

Textes liste(const Json& v) {
    Textes r;
    for (const Json& one : v) r.push_back(one.get<std::string>());
    return r;
}

std::string montre(const Textes& all) { return "[" + colle(all, ", ") + "]"; }

/** Ce que la bibliothèque écrit dans le journal pendant [f] est gardé pour le rapport. */
template <class F>
std::string muet(F f) {
    std::string premier;
    Log::to([&](const std::string& ligne) { if (premier.empty()) premier = ligne; });
    try { f(); } catch (const std::exception& e) { if (premier.empty()) premier = e.what(); }
    Log::to(nullptr);
    return premier.substr(0, 300);
}

} // namespace

std::string colle(const Textes& all, const std::string& entre) {
    std::string r;
    for (std::size_t i = 0; i < all.size(); i++) r += (i ? entre : "") + all[i];
    return r;
}

std::shared_ptr<Tdb> Cahier::base() { return laBase; }

std::map<std::string, std::vector<std::shared_ptr<TBaseModel>>>& Cahier::objets() {
    static std::map<std::string, std::vector<std::shared_ptr<TBaseModel>>> all;
    return all;
}

int Cahier::ecritures(const std::function<void()>& f) {
    int n = 0;
    moteur->compte(&n);
    f();
    moteur->compte(nullptr);
    return n;
}

void Cahier::charge() {
    objets().clear();
    const std::map<std::string, std::function<std::shared_ptr<TBaseModel>()>> modeles = {
        { "Customer", [] { return std::make_shared<Customer>(); } }, { "Product", [] { return std::make_shared<Product>(); } },
        { "Order", [] { return std::make_shared<Order>(); } }, { "Basket", [] { return std::make_shared<Basket>(); } },
    };
    // Un lien négatif est un rang (-3 = le 3e objet) : ici il devient la vraie clé locale de cet objet.
    const auto vraie = [](const std::string& modele, std::int64_t v) {
        const auto& all = objets()[modele];
        return v < 0 && static_cast<std::size_t>(-v) <= all.size() ? -all[static_cast<std::size_t>(-v - 1)]->_id.get() : v;
    };
    const Json cahier = lu();
    for (const Json& d : cahier["donnees"]) for (Json ligne : d["lignes"]) {
        if (ligne.contains("customer")) ligne["customer"] = vraie("Customer", ligne["customer"]);
        if (ligne.contains("product")) ligne["product"] = vraie("Product", ligne["product"]);
        if (ligne.contains("products")) for (Json& v : ligne["products"]) v = vraie("Product", v);
        const std::shared_ptr<TBaseModel> o = modeles.at(d["modele"])();
        o->parse(ligne);
        o->save();
        objets()[d["modele"]].push_back(o);
    }
}

Textes Cahier::joue(const std::set<std::string>& faits) {
    essais::TestApp::ready();                                                   // la base des autres essais, qui reprend sa place à la fin
    TModeler& tm = TModeler::start();
    const std::shared_ptr<Tdb> avant = tm.hasDb() ? tm.home(Tstate().clazz()) : nullptr;
    auto sqlite = std::make_unique<essais::Moteur>();
    moteur = sqlite.get();
    laBase = std::shared_ptr<Tdb>(Tdb::Builder().driver(std::move(sqlite)).dbDir(essais::dossier("cahier")).dbName("cahier").accept("ai.tambo.tmodeler.communs").accept("ai.tambo.tmodeler.model").get());
    tm.connect(laBase);

    Textes echecs;
    const std::string prepare = muet([] { charge(); });
    if (!prepare.empty()) echecs.push_back("chargement des données : " + prepare);
    if (objets()["Order"].size() != 5) return joint({ echecs, { "les données ne sont pas là" } });
    std::map<std::string, std::function<Textes()>> code;
    for (Cas all : { filtres(), tables(), vitesse(), regles(), liens(), fusion(), calculs() }) for (auto& c : all) code[c.first] = c.second;

    const Json cahier = lu();
    std::set<std::string> connus;
    std::map<std::string, std::pair<int, int>> compte;
    Textes ordre;
    const bool detail = std::getenv("TMODELER_CAS_DETAIL") != nullptr;
    for (const Json& c : cahier["cas"]) {
        const std::string nom = c["nom"], chapitre = c["chapitre"];
        connus.insert(nom);
        if (c.contains("moteurs") && c["moteurs"].dump().find("\"sqlite\"") == std::string::npos) continue;
        const Textes attendu = liste(c["attendu"]);
        Textes obtenu;
        std::string erreur = "code pas encore écrit";
        const auto f = code.find(nom);
        const auto debut = std::chrono::steady_clock::now();
        if (f != code.end()) erreur = muet([&] { obtenu = f->second(); });
        const auto duree = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - debut).count();
        if (duree > 300) std::cout << "   lent : " << nom << " " << duree << " ms\n";
        if (!compte.count(chapitre)) ordre.push_back(chapitre);
        if (f != code.end() && obtenu == attendu) { compte[chapitre].first++; continue; }
        compte[chapitre].second++;
        const std::string ligne = chapitre + " / " + nom + " : " + c["question"].get<std::string>() + "\n      attendu : " + montre(attendu) + "\n      obtenu  : " + montre(obtenu)
            + (erreur.empty() ? "" : "\n      erreur  : " + erreur);
        if (faits.count(chapitre)) echecs.push_back(ligne);
        else if (detail) std::cout << "   à venir : " << ligne << "\n";
    }
    for (const auto& c : code) if (!connus.count(c.first)) echecs.push_back(c.first + " : ce code n'a pas de cas dans cas.json");
    std::cout << "CAHIER COMMUN, C++ : ";
    for (const std::string& ch : ordre) std::cout << (ch == ordre.front() ? "" : " | ") << ch << " " << compte[ch].first << " bons " << compte[ch].second << " faux" << (faits.count(ch) ? "" : " (à venir)");
    std::cout << std::endl;
    if (avant) tm.connect(avant);          // les autres tests retrouvent leur base
    return echecs;
}

} // namespace communs

/** Le cahier commun : les mêmes réponses que la version Kotlin. */
TEST(CahierTest, memesReponsesQueKotlin) {
    const communs::Textes echecs = communs::Cahier::joue({ "filtres", "tables", "vitesse", "regles", "liens", "fusion", "calculs" });
    EXPECT_TRUE(echecs.empty()) << echecs.size() << " cas\n" << communs::colle(echecs, "\n");
}
