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
#include <regex>

#include <scheduler/TFlowX.h>
#include "samples/Session.h"
#include "support/TestApp.h"

using namespace essais;

/*
 * `TFlowX` : charger à la demande des objets de modèles différents, `size` lignes à la fois.
 *   Alice : livres A1, A2 | Bob : livre B1 | Carol : aucun livre. Tags « A2 » et « B1 ».
 */
class TFlowXTest : public TModelerTest {
protected:
    Author alice = author("Alice"), bob = author("Bob"), carol = author("Carol");

    void seed() override {
        inData([&] {
            alice.save(); bob.save(); carol.save();
            for (Book b : { book("A1", alice), book("A2", alice), book("B1", bob) }) b.save();
            tag("A2").save();
            tag("B1").save();
        });
    }
    /** L'auteur, son livre le plus récent, l'étiquette qui porte le titre du livre. */
    static TFlowX flow(int size) {
        return TFlowX(size).from(Author::tms)
            .then<Author>(Book::tms, [](auto& b, auto& a) { return b.author == a; })
            .then<Book>(Tag::tms, [](auto& t, auto& b) { return t.label == b.title.get(); });
    }
    static std::vector<TFlowX::Row> batch(TFlowX& f) {
        const auto got = std::make_shared<std::promise<std::vector<TFlowX::Row>>>();
        auto later = got->get_future();
        f.load(nullptr, [got](const std::vector<TFlowX::Row>& rows) { got->set_value(rows); });
        if (later.wait_for(std::chrono::seconds(10)) != std::future_status::ready) { ADD_FAILURE() << "le lot n'est pas arrivé"; return {}; }
        EXPECT_TRUE(awaitUntil([&] { return !f.isLoading.value(); }));
        return later.get();
    }
    static Textes names(const std::vector<TFlowX::Row>& rows) { return of(rows, [](auto& r) { return r.template root<Author>().name.get(); }); }
    static Author named(const std::string& name) { return inData([&] { return Author::tms.filter([&](auto& a) { return a.name == name; }).first(); }); }
};

TEST_F(TFlowXTest, uneLigneALaFoisAvecDesModelesDifferents) {
    TFlowX f = flow(1);
    const auto one = batch(f);
    ASSERT_EQ(one.size(), 1u);
    EXPECT_EQ(one[0].at<Author>(0).name.get(), "Alice");
    EXPECT_EQ(one[0].at<Book>(1).title.get(), "A2") << "le livre le plus récent";
    EXPECT_EQ(one[0].at<Tag>(2).label.get(), "A2");
    const auto two = batch(f);
    EXPECT_EQ(two[0].at<Author>(0).name.get(), "Bob");
    EXPECT_EQ(two[0].at<Book>(1).title.get(), "B1");
    EXPECT_EQ(f.rows.value().size(), 2u);
    const auto three = batch(f);                            // une étape sans résultat donne un objet vide, et coupe la suite
    EXPECT_EQ(three[0].at<Author>(0).name.get(), "Carol");
    EXPECT_TRUE(three[0][1].isNull());
    EXPECT_TRUE(three[0][2].isNull());
}

TEST_F(TFlowXTest, deuxLignesParChargementEtOnRowPourChacune) {
    TFlowX f = flow(2);
    Textes seen;
    std::promise<void> done;
    f.load([&](const TFlowX::Row& r) { seen.push_back(r.at<Author>(0).name.get()); }, [&](const std::vector<TFlowX::Row>&) { done.set_value(); });
    done.get_future().get();
    EXPECT_EQ(seen, (Textes{ "Alice", "Bob" }));
    EXPECT_FALSE(f.isComplete.value());
}

TEST_F(TFlowXTest, completQuandIlNyAPlusRien) {
    TFlowX f = flow(2);
    EXPECT_EQ(batch(f).size(), 2u);
    EXPECT_EQ(batch(f).size(), 1u);
    EXPECT_TRUE(f.isComplete.value());
    f.load();
    EXPECT_FALSE(f.isLoading.value()) << "tout est chargé : sans effet";
    EXPECT_EQ(f.rows.value().size(), 3u);
}

TEST_F(TFlowXTest, filtreOrdreEtSautDansLesBlocs) {
    TFlowX f(1);
    f.from(Author::tms, [](auto& s, auto& a) { s.order = -a._id; return a.name.like("%o%"); });
    Textes all;
    for (int i = 0; i < 3; i++) for (const std::string& n : names(batch(f))) all.push_back(n);
    EXPECT_EQ(all, (Textes{ "Carol", "Bob" }));

    const auto only = [](auto& a) { return a.name == "Alice"; };
    TFlowX oldest(1), second(1), grouped(1);
    oldest.from(Author::tms, only).then<Author>(Book::tms, [](auto& s, auto& b, auto& a) { s.order = +b._id; return b.author == a; });
    EXPECT_EQ(batch(oldest).at(0).at<Book>(1).title.get(), "A1");
    second.from(Author::tms, only).then<Author>(Book::tms, [](auto& s, auto& b, auto& a) { s.skip = 1; return b.author == a; });
    EXPECT_EQ(batch(second).at(0).at<Book>(1).title.get(), "A1");
    grouped.from(Author::tms, only).then<Author>(Book::tms, [](auto& s, auto& b, auto& a) { s.group = b.title; return b.author == a; });
    EXPECT_FALSE(batch(grouped).at(0).at<Book>(1).isNull());
}

TEST_F(TFlowXTest, recycleLibereEtReprendApresLesLignesGardees) {
    TFlowX f = flow(1);
    for (int i = 0; i < 3; i++) batch(f);
    f.recycle(1);
    EXPECT_EQ(f.rows.value().size(), 1u);
    EXPECT_FALSE(f.isComplete.value());
    EXPECT_EQ(names(batch(f)), (Textes{ "Bob" }));
    EXPECT_EQ(f.rows.value().size(), 2u);
    f.reset();
    EXPECT_TRUE(f.rows.value().empty());
    EXPECT_EQ(names(batch(f)), (Textes{ "Alice" }));
}

TEST_F(TFlowXTest, removeRetireLaLigneEtLeCurseurRecule) {
    TFlowX f = flow(1);
    batch(f);
    batch(f);
    f.remove(alice._id.get());
    EXPECT_EQ(names(f.rows), (Textes{ "Bob" }));
    EXPECT_EQ(names(batch(f)), (Textes{ "Bob" })) << "le curseur a reculé d'un cran : Bob est relu, puis Carol";
}

TEST_F(TFlowXTest, replaceEtPrepend) {
    TFlowX f = flow(2);
    batch(f);
    std::promise<void> replaced, added;
    f.replace(alice, [&](const TFlowX::Row&) { replaced.set_value(); });
    replaced.get_future().get();
    EXPECT_EQ(names(f.rows), (Textes{ "Alice", "Bob" }));
    f.replace(carol, [](const TFlowX::Row&) { ADD_FAILURE() << "elle n'est pas chargée : sans effet"; });
    TFlowX g = flow(1);
    batch(g);
    g.prepend(named("Bob"), [&](const TFlowX::Row&) { added.set_value(); });
    added.get_future().get();
    EXPECT_EQ(names(g.rows), (Textes{ "Bob", "Alice" }));
    EXPECT_FALSE(g.rows.value()[0].at<Book>(1).isNull());
    EXPECT_EQ(f.rows.value().size(), 2u);
}

TEST_F(TFlowXTest, cancelArreteLaLivraison) {
    TFlowX f = flow(3);
    std::atomic<int> delivered{ 0 };
    TGate::dataAwait(Author::tms, [&] { f.load([&](const TFlowX::Row&) { delivered++; }); f.cancel(); });      // la base est prise : rien n'est encore lu
    EXPECT_TRUE(awaitUntil([&] { return !f.isLoading.value(); }));
    EXPECT_LT(delivered, 3);
    EXPECT_EQ(names(batch(f)).size(), 3u) << "le chargement suivant repart";
}

TEST_F(TFlowXTest, uneErreurRemonteEtLeChargementSArrete) {
    TFlowX f(1);
    f.from(Author::tms, [](auto& a) -> Tx { if (a.name.empty()) throw std::runtime_error("boom"); return a.name == "x"; });
    std::promise<std::string> why;
    f.load(nullptr, nullptr, [&](const std::exception& e) { why.set_value(e.what()); });
    EXPECT_EQ(why.get_future().get(), "boom");
    EXPECT_TRUE(awaitUntil([&] { return !f.isLoading.value(); }));
    EXPECT_EQ(f.error.value(), "boom");
}

TEST_F(TFlowXTest, unMauvaisTypeEstUneErreurQuiLeDit) {
    TFlowX f = flow(1);
    const auto row = batch(f).at(0);
    try { row.at<Book>(0); FAIL(); } catch (const std::exception& e) { EXPECT_STREQ(e.what(), "TFlowX : l'étape 1 est un Author, pas un Book"); }
    try { TFlowX(1).from(Author::tms).then<Tag>(Book::tms, [](auto& b, auto& t) { return b.title == t.label.get(); }); FAIL(); }
    catch (const std::exception& e) { EXPECT_STREQ(e.what(), "TFlowX : l'étape d'avant est un Author, pas un Tag"); }
}

/* L'étape `merge` : ce qui vit après le chargement, le nombre de requêtes, et les refus. Les réponses sont dans le cahier commun. */
class TFlowXMergeTest : public TFlowXTest {
protected:
    static TFlowX books(int size) { return TFlowX(size).from(Author::tms).merge(Book::tms); }
    static Textes shown(const TFlowX& f, std::size_t from = 0) {
        Textes r;
        for (const auto& row : f.rows.value()) if (from) from--; else r.push_back(row.at<Author>(0).name.get() + ":" + (row[1].isNull() ? "-" : row.at<Book>(1).title.get()));
        return r;
    }
    static Textes load(TFlowX& f) { const std::size_t before = f.rows.value().size(); batch(f); return shown(f, before); }
    static ::testing::AssertionResult shows(const TFlowX& f, const Textes& expected) {
        return awaitUntil([&] { return shown(f) == expected; }, 3000) << ", montré : " << ::testing::PrintToString(shown(f));
    }
    static std::string failure(TFlowX f) {
        std::promise<std::string> why;
        f.load(nullptr, nullptr, [&](const std::exception& e) { why.set_value(e.what()); });
        auto later = why.get_future();
        return later.wait_for(std::chrono::seconds(3)) == std::future_status::ready ? later.get() : "accepté";
    }
    static Author again(const Author& a) { return inData([&] { return Author::tms.get(a._id.get()); }); }
    static Book titled(const std::string& t) { return inData([&] { return Book::tms.filter([&](auto& b) { return b.title == t; }).first(); }); }
};

TEST_F(TFlowXMergeTest, removeRetireToutesLesLignesDeLaRacine) {
    TFlowX f = books(2);
    EXPECT_EQ(load(f), (Textes{ "Alice:A1", "Alice:A2" }));
    f.remove(alice._id.get());
    inData([&] { alice.del(); });
    EXPECT_EQ(shown(f), Textes{});
    EXPECT_EQ(load(f), (Textes{ "Bob:B1", "Carol:-" })) << "la suite n'est pas sautée";
}

TEST_F(TFlowXMergeTest, replaceSuitUneRacineQuiGagneOuPerdDesLignes) {
    TFlowX f = books(3);
    EXPECT_EQ(load(f), (Textes{ "Alice:A1", "Alice:A2", "Bob:B1" }));
    inData([&] { book("A3", alice).save(); });
    f.replace(again(alice));
    EXPECT_TRUE(shows(f, { "Alice:A1", "Alice:A2", "Alice:A3", "Bob:B1" }));
    EXPECT_EQ(load(f), (Textes{ "Carol:-" })) << "ni Bob deux fois, ni Carol sautée";
    inData([&] { for (const char* t : { "A1", "A2", "A3" }) titled(t).del(); });
    f.replace(again(alice));
    EXPECT_TRUE(shows(f, { "Alice:-", "Bob:B1", "Carol:-" }));
}

TEST_F(TFlowXMergeTest, replaceRetireLaRacineQueLeFiltreNeGardePlus) {
    TFlowX f(9);
    f.from(Author::tms, [](auto& a) { return a.name != "Carol"; }).merge(Book::tms, [](auto& b) { return b.pages > 50; });
    EXPECT_EQ(load(f), (Textes{ "Alice:A1", "Alice:A2", "Bob:B1" }));
    inData([&] { Book b = titled("B1"); b.pages = 10; b.save(); });
    f.replace(again(bob));
    EXPECT_TRUE(shows(f, { "Alice:A1", "Alice:A2" }));
}

TEST_F(TFlowXMergeTest, prependMetEnTeteToutesLesLignesDuneRacine) {
    TFlowX f(9);
    f.from(Author::tms, [](auto& a) { return a.name == "Bob"; }).merge(Book::tms, [](auto& s, auto& b) { s.order = -b._id; });
    load(f);
    f.prepend(again(alice));                                // le filtre de départ ne la donnait pas : c'est l'application qui l'ajoute
    EXPECT_TRUE(shows(f, { "Alice:A2", "Alice:A1", "Bob:B1" }));
    TFlowX fresh = books(1);
    fresh.prepend(author("Dave"));                          // jamais enregistré
    EXPECT_TRUE(shows(fresh, { "Dave:-" }));
}

TEST_F(TFlowXMergeTest, uneDemandeImpossibleEstDiteMemeQuandLesTablesSontVides) {
    inData([] { Book::tms.clear(); Author::tms.clear(); Tag::tms.clear(); });
    EXPECT_EQ(errorIn(Tag::tms, [] { Tag::tms.merge(Author::tms); }).message, "Author n'a aucun lien avec Tag");
    EXPECT_EQ(failure(TFlowX(5).from(Tag::tms).merge(Author::tms)), "Author n'a aucun lien avec Tag");
}

TEST_F(TFlowXMergeTest, sizeDansFromEstRefuseIlSeDonneATFlowX) {
    EXPECT_EQ(failure(TFlowX(5).from(Author::tms, [](auto& s, auto&) { s.size = 3; })), "TFlowX : le nombre de lignes se donne à TFlowX(n) ; `size` ne sert que dans `merge`");
}

TEST_F(TFlowXMergeTest, plusieursCriteresDeTriSansFusion) {
    inData([] { Author b = author("Bob", 60); b.email = "b2@example.com"; b.save(); });
    TFlowX f(9);
    f.from(Author::tms, [](auto& s, auto& a) { s.order = +a.name && -a.age; });
    EXPECT_EQ(of(batch(f), [](auto& r) { const Author& a = r.template root<Author>(); return a.name.get() + " " + std::to_string(a.age.get()); }), (Textes{ "Alice 30", "Bob 60", "Bob 30", "Carol 30" }));
}

TEST_F(TFlowXMergeTest, deuxModelesDeDeuxBasesSontRefuses) {
    autreBase(Jar().clazz().getPackage());
    EXPECT_EQ(errorIn(Author::tms, [] { Author::tms.merge(Jar::tms); }).message, "Author et Jar ne sont pas dans la même base : une fusion n'en lit qu'une");
}

TEST_F(TFlowXMergeTest, uneSeuleRequeteParPageEtLaBasePasseParSesIndex) {
    auto driver = std::make_unique<Ecoute>();
    Ecoute& base = *driver;
    autreBase(Jar().clazz().getPackage(), std::move(driver));
    inData([] {
        std::vector<Shelf> shelves(5);
        for (int n = 1; n <= 5; n++) { shelves[n - 1].name = "étagère " + std::to_string(n); if (n % 2 == 0) shelves[n - 1].id = n; shelves[n - 1].save(); }
        std::vector<Jar> jars(60);
        for (int n = 0; n < 60; n++) { jars[n].label = "bocal " + std::to_string(n); jars[n].shelf = shelves[n % 5]; }
        Jar::tms.save(jars);
    });
    const std::vector<std::pair<std::string, TFlowX>> asks = {
        { "un bocal et son étagère", TFlowX(25).from(Jar::tms).merge(Shelf::tms) },
        { "une étagère et ses bocaux", TFlowX(25).from(Shelf::tms).merge(Jar::tms) },
        { "une étagère et son dernier bocal", TFlowX(25).from(Shelf::tms).merge(Jar::tms, [](auto& s, auto&) { s.size = 1; }) },
    };
    for (auto [what, f] : asks) {
        base.asked.clear();
        batch(f);
        ASSERT_EQ(base.asked.size(), 1u) << what;
        const std::string plan = base.executeQuery("EXPLAIN QUERY PLAN " + std::string(base.asked[0]));
        EXPECT_FALSE(std::regex_search(plan, std::regex("SCAN t1"))) << what << " : la table ajoutée est lue en entier\n" << plan;
    }
}
