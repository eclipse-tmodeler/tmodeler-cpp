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
#include <set>

#include "samples/Session.h"
#include "support/TestApp.h"

using namespace essais;

/* Calculs faits par la base, écritures groupées : ce que le cahier commun ne montre pas (les types, les abonnés, ce que voit un autre programme). */
class CalcTest : public TModelerTest {
protected:
    static std::int64_t outside(const std::string& sql) { return vuDehors(*Author::tms.db(), sql); }
    template <class F>
    static std::string why(F f) { try { f(); } catch (const std::exception& e) { return e.what(); } return "accepté"; }
};

TEST_F(CalcTest, unCalculGardeLeTypeDeSonChamp) {
    inData([] {
        Author a = author("Alice", 30, 0.1), b = author("Bob", 30, 0.2);
        Author::tms.save(a, b);
        Book x = book("a", 3), y = book("b", 4), z = book("c", 9, Status::PUBLISHED);
        Book::tms.save(x, y, z);
    });
    inData([] {
        const std::optional<std::int64_t> pages = Book::tms.calc([](auto& b) { return b.pages.sum(); }).value();
        const std::optional<double> mean = Book::tms.calc([](auto& b) { return b.pages.avg(); }).value();
        const std::optional<std::int64_t> many = Book::tms.calc([](auto& b) { return b.title.count(); }).value();
        const std::optional<double> rating = Author::tms.calc([](auto& a) { return a.rating.sum(); }).value();
        const std::optional<std::string> last = Book::tms.calc([](auto& b) { return b.title.max(); }).value();
        EXPECT_EQ(pages, 16);
        EXPECT_EQ(mean, 16.0 / 3);
        EXPECT_EQ(many, 3);
        EXPECT_EQ(rating, 0.1 + 0.2);
        EXPECT_EQ(last, "c");
        const auto by = Book::tms.calc([](auto& s, auto& b) { s.group = b.status; return b.pages.max(); });
        ASSERT_EQ(by.size(), 2u);
        EXPECT_EQ(by[0].group<Status>(), Status::DRAFT);
        EXPECT_EQ(by[0].value, 4);
        EXPECT_EQ(by[1].group<Status>(), Status::PUBLISHED);
        EXPECT_EQ(by[1].value, 9);
        EXPECT_EQ(Book::tms.distinct([](auto& b) { return b.status; }), (std::vector<Status>{ Status::DRAFT, Status::PUBLISHED }));
    });
}

TEST_F(CalcTest, unGroupeParObjetParCentaines) {
    std::vector<Author> authors;
    for (int i = 1; i <= 900; i++) authors.push_back(author("A" + std::to_string(i)));
    inData([&] {
        Author::tms.save(authors);
        std::vector<Book> books;
        for (const Author& a : authors) books.push_back(book("de " + a.name.get(), a._id.get(), Status::DRAFT, &a));
        Book::tms.save(books);
    });
    const auto all = inData([] { return Book::tms.calc([](auto& s, auto& b) { s.group = b.author; return b.pages.sum(); }); });
    ASSERT_EQ(all.size(), 900u);
    for (const auto& row : all) EXPECT_EQ(row.value, row.group<Author>()._id.get());
    std::set<std::string> names;
    for (const Author& a : inData([] { return Book::tms.distinct([](auto& b) { return b.author; }); })) names.insert(a.name.get());
    EXPECT_EQ(names.size(), 900u);
}

TEST_F(CalcTest, uneDemandeSansAucunSensEstRefusee) {
    inData([] {
        EXPECT_EQ(why([] { SecretNote::tms.calc([](auto& n) { return n.amount.sum(); }); }), "SecretNote.amount.sum() : ce champ est chiffré, la base ne connaît pas sa valeur");
        EXPECT_EQ(why([] { SecretNote::tms.distinct([](auto& n) { return n.content; }); }), "SecretNote.content : ce champ est chiffré, la base ne connaît pas sa valeur");
        EXPECT_EQ(why([] { Book::tms.calc([](auto& s, auto& b) { s.group = b.tags; return b.pages.sum(); }); }), "Book.tags : ce champ ne peut pas servir ici");
        EXPECT_EQ(why([] { Book::tms.del([](auto& b) { return b.pages.sum() > 3; }); }), "Book : un calcul ne choisit pas des lignes");
        EXPECT_EQ(SecretNote::tms.calc([](auto& n) { return n.amount.count(); }).value(), 0) << "un compte, lui, ne lit pas la valeur";
    });
}

TEST_F(CalcTest, lObjetDunGroupeEstDansLaMemeBase) {
    autreBase(Jar().clazz().getPackage());
    EXPECT_EQ(errorIn(Loan::tms, [] { Loan::tms.calc([](auto& s, auto& l) { s.group = l.jar; return l._id.count(); }); }).message, "Loan.jar : l'objet cité est dans une autre base");
}

// ---------------------------------------------------------------- modifier et supprimer par filtre

TEST_F(CalcTest, modifierOuSupprimerParFiltrePrevientUneSeuleFois) {
    inData([] { std::vector<Author> all; for (int i = 1; i <= 5; i++) all.push_back(author("A" + std::to_string(i), i)); Author::tms.save(all); });
    const auto seen = std::make_shared<std::vector<std::size_t>>();
    const auto watching = std::make_shared<bool>(true);
    Author::tms.onChange([=](const KeysType& keys) { if (*watching) seen->push_back(keys.size()); });
    EXPECT_EQ(inData([] { return Author::tms.update([](auto& a) { return a.age > 2; }, [](auto& a) { a.active = false; }); }), 3);
    EXPECT_EQ(*seen, (std::vector<std::size_t>{ 3 }));
    EXPECT_EQ(inData([] { return Author::tms.del([](auto& a) { return a.age <= 2; }); }), 2);
    EXPECT_EQ(*seen, (std::vector<std::size_t>{ 3, 2 }));
    EXPECT_EQ(inData([] { return Author::tms.update([](auto& a) { return a.age > 99; }, [](auto& a) { a.active = true; }) + Author::tms.del([](auto& a) { return a.age > 99; }); }), 0);
    EXPECT_EQ(*seen, (std::vector<std::size_t>{ 3, 2 })) << "rien de changé : personne n'est prévenu";
    EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Author::tms.name() + " WHERE active = 0"), 3);
    *watching = false;
}

TEST_F(CalcTest, uneLigneModifieeParFiltreEstAEnvoyer) {
    Author a = author("Alice"), b = author("Bob");
    a.id = 501;
    b.id = 502;
    inData([&] { Author::tms.save(true, a, b); });
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    inData([] { Author::tms.update([](auto& v) { return v.name == "Alice"; }, [](auto& v) { v.age = 41; }); });
    EXPECT_EQ(inData([] { return of(Author::tms.all(), [](auto& v) { return v.name.get() + (v.onUpdate() ? " à envoyer" : ""); }); }), (Textes{ "Alice à envoyer", "Bob" }));
}

// ---------------------------------------------------------------- tout ou rien

TEST_F(CalcTest, lesAbonnesDunGroupeSontPrevenusALaFinQuandToutEstLa) {
    const auto seen = std::make_shared<std::vector<std::int64_t>>();
    const auto watching = std::make_shared<bool>(true);
    Tag::tms.onChange([=](const KeysType&) { if (*watching) seen->push_back(outside("SELECT COUNT(*) FROM " + Author::tms.name())); });
    inData([&] {
        EXPECT_TRUE(atomic([&] {
            tag("un").save();
            EXPECT_TRUE(seen->empty());
            EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Tag::tms.name()), 0) << "un autre programme ne voit rien avant la fin";
            EXPECT_EQ(Tag::tms.all().size(), 1u) << "ce qui est écrit se relit dans le groupe";
            author("Alice").save();
        }));
    });
    EXPECT_EQ(*seen, (std::vector<std::int64_t>{ 1 }));
    *watching = false;
}

TEST_F(CalcTest, unGroupeAnnuleNeLaisseRienEtNePrevientPersonne) {
    inData([] { author("Alice").save(); });
    const int states = inData([] { return Tstate::tms.size(); });
    const auto calls = std::make_shared<int>(0);
    const auto watching = std::make_shared<bool>(true);
    for (const TmsGb* tms : { static_cast<const TmsGb*>(&Author::tms), static_cast<const TmsGb*>(&Tag::tms) }) tms->onChange([=](const KeysType&) { if (*watching) ++*calls; });
    journal([] { EXPECT_FALSE(inData([] { return atomic([] { tag("un").save(); author("Alice").save(); tag("deux").save(); }); })); });
    EXPECT_TRUE(errorIn(Tag::tms, [] { atomic([] { tag("un").save(); author("Alice").save(); }); }).regle);
    EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Tag::tms.name()), 0);
    EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Author::tms.name()), 1);
    EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Tstate::tms.name()), states);
    EXPECT_EQ(*calls, 0);
    EXPECT_FALSE(TdbAtomic::isOpen());
    *watching = false;
}

TEST_F(CalcTest, unGroupeDansUnGroupeNeFaitQuUnAvecLui) {
    const auto labels = [] { return inData([] { return of(Tag::tms.all(), [](auto& t) { return t.label.get(); }); }); };
    EXPECT_TRUE(inData([] { return atomic([] { tag("un").save(); EXPECT_TRUE(atomic([] { tag("deux").save(); })); }); }));
    EXPECT_EQ(labels(), (Textes{ "un", "deux" }));
    inData([] { author("Alice").save(); });
    journal([] {
        EXPECT_FALSE(inData([] { return atomic([] { atomic([] { tag("trois").save(); }); author("Alice").save(); }); })) << "refusé après la fin du petit : il part aussi";
        EXPECT_FALSE(inData([] { return atomic([] { tag("quatre").save(); try { atomic([] { author("Alice").save(); }); } catch (const TdbRefused&) {} }); })) << "refusé dans le petit : le grand part aussi";
    });
    EXPECT_EQ(labels(), (Textes{ "un", "deux" }));
}

TEST_F(CalcTest, uneSuppressionAnnuleeRemetAussiCeQuElleEmportait) {
    Clinic clinic;
    clinic.name = "Bali";
    clinic.beds = 3;
    inData([&] {
        Visit::tms.clear(); Room::tms.clear(); Clinic::tms.clear();
        clinic.save();
        for (const char* n : { "a", "b" }) { Room r; r.name = n; r.clinic = clinic; r.save(); }
        author("Alice").save();
    });
    journal([&] { EXPECT_FALSE(inData([&] { return atomic([&] { clinic.del(); EXPECT_EQ(Room::tms.all().size(), 0u) << "ses salles partent avec elle"; author("Alice").save(); }); })); });
    EXPECT_EQ(inData([] { return of(Room::tms.all(), [](auto& r) { return r.name.get() + ":" + r.clinic->name.get(); }); }), (Textes{ "a:Bali", "b:Bali" }));
    EXPECT_TRUE(inData([&] { return atomic([&] { clinic.del(); }); }));
    EXPECT_EQ(inData([] { return Room::tms.size() + Clinic::tms.size(); }), 0);
}

TEST_F(CalcTest, unObjetDejaEnvoyeSupprimePuisAnnuleNestPlusASupprimer) {
    Author alice = author("Alice");
    alice.id = 501;
    inData([&] { alice.save(); author("Bob").save(); });
    journal([&] { EXPECT_FALSE(inData([&] { return atomic([&] { alice.del(); EXPECT_TRUE(alice.onActionDelete()); author("Bob").save(); }); })); });
    EXPECT_FALSE(alice.onActionDelete());
    EXPECT_FALSE(inData([&] { return Author::tms.get(alice._id.get()).onActionDelete(); })) << "dans la base non plus";
    EXPECT_EQ(inData([] { return Author::tms.del([](auto& a) { return a.id == 501; }); }), 1) << "il se supprime ensuite normalement";
    EXPECT_TRUE(inData([&] { return Author::tms.get(alice._id.get()).onActionDelete(); }));
}
