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

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <db/TsqliteDriver.h>
#include <modeler/TModeler.h>
#include <scheduler/TGate.h>
#include "samples/Models.h"

namespace essais {

using namespace ai::tambo::tmodeler;
using namespace samples;

/** Démarre TModeler une fois pour tous les essais : une base SQLite temporaire, aucun serveur, aucune extension. */
struct TestApp {
    static void ready();
    /** Vide les tables des exemples. */
    static void reset();
    /** Pour des essais qui ne font que lire : les données de [who] ne sont préparées qu'une fois. */
    static void seedOnce(const std::string& who, const std::function<void()>& seed);
};

/** Repart d'une base vide avant chaque essai. */
class TModelerTest : public ::testing::Test {
protected:
    void SetUp() override {
        TestApp::ready();
        if (!sharedDataset()) TestApp::reset();
        seed();
    }
    /** Vrai pour une classe d'essais qui ne fait que lire des données préparées par [TestApp::seedOnce]. */
    virtual bool sharedDataset() const { return false; }
    virtual void seed() {}
};

/** Fait [block] dans `TGate`, et attend ce qu'il rend. */
template <class F>
auto inData(F&& block) {
    if constexpr (std::is_void_v<std::invoke_result_t<F&>>) TGate::dataAwait(block);
    else return TGate::dataResult(block);
}

/** Ce que reçoit `onError` quand le bloc est refusé ; faux si tout s'est bien passé. */
struct Refus {
    bool dit = false, regle = false;
    std::string message;
    std::vector<std::string> raisons;
    explicit operator bool() const { return dit; }
};

template <class F>
Refus errorIn(const TmsGb& tms, F&& block) {
    Refus r;
    TGate::dataAwait(tms, [&](const std::exception& e) {
        r.dit = true;
        r.message = e.what();
        if (const auto* refused = dynamic_cast<const TdbRefused*>(&e)) { r.regle = true; r.raisons = refused->reasons(); }
    }, block);
    return r;
}

/** Attend, 10 secondes au plus, qu'une condition devienne vraie. */
template <class F>
::testing::AssertionResult awaitUntil(F&& condition, int ms = 10000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > end) return ::testing::AssertionFailure() << "toujours pas vrai après " << ms << " ms";
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return ::testing::AssertionSuccess();
}

/** Ce que la bibliothèque écrit dans le journal pendant [f]. */
std::string journal(const std::function<void()>& f);
/** Un dossier neuf, pour une base de plus. */
std::string dossier(const std::string& nom);
/** Ce que voit un autre programme qui ouvre la même base. */
std::int64_t vuDehors(const Tdb& db, const std::string& sql);

/** SQLite, qui note chaque question reçue. */
class Ecoute : public TsqliteDriver {
public:
    using TsqliteDriver::executeQuery;
    bool executeQuery(const std::string& sql, const std::vector<Tany>& values, const Each& each) override { asked.push_back(sql); return TsqliteDriver::executeQuery(sql, values, each); }
    std::vector<std::string> asked;
};

/** Branche une base de plus, pour les modèles de ce package. */
std::shared_ptr<Tdb> autreBase(const std::string& package, std::unique_ptr<TdbDriver> driver = nullptr);

/** Les objets d'exemple, en mémoire (pas encore enregistrés). */
Author author(const std::string& name, std::int64_t age = 30, double rating = 3.0, bool active = true);
Book book(const std::string& title, std::int64_t pages = 100, Status status = Status::DRAFT, const Author* by = nullptr);
inline Book book(const std::string& title, const Author& by) { return book(title, 100, Status::DRAFT, &by); }
Tag tag(const std::string& label);

/**
 * Les données communes aux essais des requêtes, enregistrées dans cet ordre :
 * Alice 30 ans 4,5 ; Bob 25 ans 3,0 ; Carol 35 ans 5,0 ; Dave 40 ans 2,0 (inactif) ; Eve 22 ans 4,0 ; Frank 30 ans 3,5.
 */
void seedAuthors();

using Textes = std::vector<std::string>;

/** Un texte par objet : `of(all, [](auto& a) { return a.name.get(); })`. */
template <class L, class F>
auto of(const L& all, F&& f) {
    std::vector<std::decay_t<std::invoke_result_t<F&, const typename L::value_type&>>> r;
    for (const auto& v : all) r.push_back(f(v));
    return r;
}

} // namespace essais
