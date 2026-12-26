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

#include "support/TestApp.h"

using namespace essais;

/*
 * Interroger les données (celles de `seedAuthors`) :
 *
 *     Author::tms.filter([](auto& a) { return a.age > 25 && a.active == true; });
 */
class FilterTest : public TModelerTest {
protected:
    bool sharedDataset() const override { return true; }
    void seed() override { TestApp::seedOnce("requetes", seedAuthors); }

    /** Les noms trouvés, triés. */
    template <class F>
    static Textes names(F condition) {
        Textes r = of(inData([&] { return Author::tms.filter(condition); }), [](auto& a) { return a.name.get(); });
        std::sort(r.begin(), r.end());
        return r;
    }
};

TEST_F(FilterTest, comparer) {
    EXPECT_EQ(names([](auto& a) { return a.name == "Bob"; }), (Textes{ "Bob" }));
    EXPECT_EQ(names([](auto& a) { return a.name != "Frank"; }), (Textes{ "Alice", "Bob", "Carol", "Dave", "Eve" }));
    EXPECT_EQ(names([](auto& a) { return a.age > 30; }), (Textes{ "Carol", "Dave" }));
    EXPECT_EQ(names([](auto& a) { return a.age < 30; }), (Textes{ "Bob", "Eve" }));
    EXPECT_EQ(names([](auto& a) { return a.age >= 30; }), (Textes{ "Alice", "Carol", "Dave", "Frank" }));
    EXPECT_EQ(names([](auto& a) { return a.age <= 30; }), (Textes{ "Alice", "Bob", "Eve", "Frank" }));
    EXPECT_EQ(names([](auto& a) { return a.rating >= 4.5; }), (Textes{ "Alice", "Carol" }));
    EXPECT_EQ(names([](auto& a) { return a.active == false; }), (Textes{ "Dave" }));
    EXPECT_EQ(names([](auto& a) { return a.name == "Nobody"; }), Textes{});
}

TEST_F(FilterTest, motif) {
    EXPECT_EQ(names([](auto& a) { return a.name.like("Al%"); }), (Textes{ "Alice" }));
    EXPECT_EQ(names([](auto& a) { return a.name.like("%e"); }), (Textes{ "Alice", "Dave", "Eve" }));
}

TEST_F(FilterTest, uneListe) {
    EXPECT_EQ(names([](auto& a) { return a.age.into({ 22, 25 }); }), (Textes{ "Bob", "Eve" }));
    EXPECT_EQ(names([](auto& a) { return a.age.outOf({ 22, 25 }); }), (Textes{ "Alice", "Carol", "Dave", "Frank" }));
}

TEST_F(FilterTest, combiner) {
    EXPECT_EQ(names([](auto& a) { return a.age == 30 && a.rating < 5.0; }), (Textes{ "Alice", "Frank" }));
    EXPECT_EQ(names([](auto& a) { return a.age < 23 || a.age > 39; }), (Textes{ "Dave", "Eve" }));
}

TEST_F(FilterTest, sansFiltreTout) {
    EXPECT_EQ(inData([] { Author t; return Author::tms.with(t).lazy().filter().build().size(); }), 6u);
}

/* Trier et paginer : `.order(+a.age)` croissant, `.order(-a.age)` décroissant, `.sub(25, 0)` 25 lignes depuis la première. */
class OrderAndPaginationTest : public FilterTest {
protected:
    template <class F>
    static Textes page(F sort, int size = 0, int offset = 0) {
        return of(inData([&] {
            Author t;
            const auto ordered = Author::tms.with(t).lazy().filter().order(sort(t));
            return (size ? ordered.sub(size, offset) : ordered).build();
        }), [](auto& a) { return a.name.get(); });
    }
};

TEST_F(OrderAndPaginationTest, trier) {
    EXPECT_EQ(page([](auto& a) { return +a._id; }), (Textes{ "Alice", "Bob", "Carol", "Dave", "Eve", "Frank" }));
    EXPECT_EQ(page([](auto& a) { return -a._id; }), (Textes{ "Frank", "Eve", "Dave", "Carol", "Bob", "Alice" }));
    const Textes oldest = page([](auto& a) { return -a.age; });
    EXPECT_EQ(oldest.front(), "Dave");
    EXPECT_EQ(oldest.back(), "Eve");
}

TEST_F(OrderAndPaginationTest, pagine) {
    const auto by = [](auto& a) { return +a._id; };
    EXPECT_EQ(page(by, 2), (Textes{ "Alice", "Bob" }));
    EXPECT_EQ(page(by, 2, 2), (Textes{ "Carol", "Dave" }));
    EXPECT_EQ(page(by, 2, 4), (Textes{ "Eve", "Frank" }));
    EXPECT_EQ(page(by, 2, 6), Textes{});
    EXPECT_EQ(page(by, 5, 5), (Textes{ "Frank" }));
}

TEST_F(OrderAndPaginationTest, filtrerTrierPaginer) {
    const auto two = inData([] { Author t; return Author::tms.with(t).lazy().filter(t.active == true).order(-t.age).sub(2, 0).build(); });
    ASSERT_EQ(two.size(), 2u);
    EXPECT_EQ(two[0].name.get(), "Carol");
}

/* Filtrer sur un lien : on compare le lien à un objet, ou à une liste d'objets avec `into`. Aucune jointure à écrire. */
class RelationQueryTest : public TModelerTest {
protected:
    Author alice = author("Alice"), bob = author("Bob");

    void seed() override {
        inData([&] {
            alice.save();
            bob.save();
            for (Book b : { book("A1", 100, Status::PUBLISHED, &alice), book("A2", alice), book("B1", 100, Status::PUBLISHED, &bob) }) b.save();
        });
    }
    template <class F>
    static Textes titles(F condition) {
        Textes r = of(inData([&] { return Book::tms.filter(condition); }), [](auto& b) { return b.title.get(); });
        std::sort(r.begin(), r.end());
        return r;
    }
};

TEST_F(RelationQueryTest, lienEtEnumeration) {
    EXPECT_EQ(titles([&](auto& b) { return b.author == alice; }), (Textes{ "A1", "A2" }));
    EXPECT_EQ(titles([&](auto& b) { return b.author == bob; }), (Textes{ "B1" }));
    EXPECT_EQ(titles([&](auto& b) { return b.author.into({ alice, bob }); }), (Textes{ "A1", "A2", "B1" }));
    EXPECT_EQ(titles([](auto& b) { return b.status == Status::PUBLISHED; }), (Textes{ "A1", "B1" }));
    EXPECT_EQ(titles([&](auto& b) { return b.author == alice && b.status == Status::PUBLISHED; }), (Textes{ "A1" }));
}

/* La requête envoyée au serveur (`t_cmd`) est exécutée telle quelle par MySQL : ses textes doivent y rester justes. */
class ServerCommandTest : public TModelerTest {
protected:
    template <class F>
    static std::string command(F condition) { Author t; return Author::tms.with(t).lazy().filter(condition(t)).build4server(); }
    static ::testing::AssertionResult has(const std::string& all, const std::string& part) {
        return all.find(part) != std::string::npos ? ::testing::AssertionSuccess() : ::testing::AssertionFailure() << "« " << part << " » n'est pas dans : " << all;
    }
};

TEST_F(ServerCommandTest, texteEntreApostrophes) { EXPECT_TRUE(has(command([](auto& a) { return a.name == R"(a\b'c"d)"; }), R"(= 'a\\b''c"d')")); }

TEST_F(ServerCommandTest, listesEtBooleen) {
    EXPECT_TRUE(has(command([](auto& a) { return a.name.into({ "Ana", "Bob" }); }), "IN ('Ana', 'Bob')"));
    EXPECT_TRUE(has(command([](auto& a) { return a.name.into(std::vector<std::string>{}); }), "1 = 0"));
    EXPECT_TRUE(has(command([](auto& a) { return a.active == true; }), "= 1"));
}
