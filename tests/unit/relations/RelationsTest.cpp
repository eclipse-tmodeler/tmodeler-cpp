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
#include <stdexcept>

#include "samples/Session.h"
#include "support/TestApp.h"

using namespace essais;

/* `ModelField<Author> author;` : un livre a un auteur. En base, une clé ; l'objet est lu au premier usage : `book.author->name`. */
class ModelFieldTest : public TModelerTest {
protected:
    Author alice = author("Alice"), bob = author("Bob");
    void seed() override { inData([&] { alice.save(); bob.save(); }); }
    static Book again(const Book& b) { return inData([&] { return Book::tms.get(b._id.get()); }); }
};

TEST_F(ModelFieldTest, affecterPuisRelireATraversLObjet) {
    Book b = book("TModeler", alice);
    inData([&] { b.save(); });
    EXPECT_EQ(again(b).author->name.get(), "Alice");
}

TEST_F(ModelFieldTest, availableDitSiLObjetEstLa) {
    Book b = book("Sans auteur");
    EXPECT_FALSE(b.author.available());
    b.author = alice;
    EXPECT_TRUE(b.author.available());
}

TEST_F(ModelFieldTest, unLienAbsentNePlantePas) {
    Book b = book("Orphelin");
    inData([&] { b.save(); });
    const Book back = again(b);
    EXPECT_FALSE(back.author.available());
    EXPECT_EQ(back.author->name.get(), "");
    EXPECT_EQ(back.title.get(), "Orphelin");
}

TEST_F(ModelFieldTest, plusieursObjetsOntLeMemeAuteur) {
    inData([&] { book("Livre 1", alice).save(); book("Livre 2", alice).save(); });
    EXPECT_EQ(inData([] { return of(Book::tms.all(), [](auto& b) { return b.author->name.get(); }); }), (Textes{ "Alice", "Alice" }));
}

TEST_F(ModelFieldTest, changerLeLien) {
    Book b = book("Livre", alice);
    inData([&] { b.save(); });
    b.author = bob;
    inData([&] { b.update(); });
    EXPECT_EQ(again(b).author->name.get(), "Bob");
}

/* `ListField<Tag> tags;` : un livre a plusieurs étiquettes. Les enregistrer AVANT de les ajouter : la liste ne garde que leurs clés. */
class ListFieldTest : public TModelerTest {
protected:
    std::vector<Tag> tags = { tag("a"), tag("b"), tag("c"), tag("d") };
    void seed() override { inData([&] { for (Tag& t : tags) t.save(); }); }

    template <class L>
    static std::string labels(const L& all) { std::string r; for (const Tag& t : all) r += t.label.get(); return r; }
    static std::string saved(Book& b) { inData([&] { b.save(); }); return inData([&] { return labels(Book::tms.get(b._id.get()).tags); }); }
    /** Un livre et ses étiquettes a, b, c, relu par une fusion, qui ne lit pas ses listes. */
    Book light() {
        inData([&] {
            Author alice = author("Alice");
            alice.save();
            Book b = book("Léger", alice);
            b.tags = std::vector<Tag>(tags.begin(), tags.begin() + 3);
            b.save();
        });
        return inData([] { return Book::tms.merge(Author::tms).first<Book>(); });
    }
};

TEST_F(ListFieldTest, uneListeNeuveEstVide) {
    Book b = book("Livre");
    EXPECT_TRUE(b.tags.empty());
    EXPECT_EQ(b.tags.size(), 0);
    inData([&] { b.save(); });
    EXPECT_EQ(inData([&] { return Book::tms.get(b._id.get()).tags.size(); }), 0);
}

TEST_F(ListFieldTest, ajouterPuisRelireDansLOrdre) {
    Book b = book("TModeler");
    b.tags.add(tags[2]);
    b.tags.add(tags[0]);
    b.tags.addAll(std::vector<Tag>{ tags[1] });
    EXPECT_EQ(saved(b), "cab");
    EXPECT_EQ(b.tags.first().label.get(), "c");
    EXPECT_EQ(b.tags.last().label.get(), "b");
}

TEST_F(ListFieldTest, retirerEtVider) {
    Book b = book("Retraits");
    b.tags.add(tags[0]);
    b.tags.add(tags[1]);
    EXPECT_EQ(b.tags.size(), 2);
    b.tags.remove(tags[0]);
    EXPECT_EQ(b.tags.size(), 1);
    EXPECT_EQ(b.tags.first().label.get(), "b");
    b.tags.clear();
    EXPECT_TRUE(b.tags.empty());
}

TEST_F(ListFieldTest, uneListeLueSansSesObjetsNenPerdAucun) {
    Book b = light();
    EXPECT_EQ(b.tags.size(), 3);
    EXPECT_EQ(labels(b.tags.get()), "");
    b.title = "Autre titre";
    EXPECT_EQ(saved(b), "abc");
    b.tags.add(tags[3]);
    EXPECT_EQ(saved(b), "abcd");
    EXPECT_EQ(labels(b.tags.get()), "d") << "les objets ajoutés sont là";
    EXPECT_TRUE(b.tags.remove(tags[1]));
    EXPECT_FALSE(b.tags.remove(tags[1]));
    EXPECT_EQ(saved(b), "acd");
    b.tags.add(0, tags[1]);
    EXPECT_EQ(saved(b), "bacd");
    b.tags.set(-1, tags[1]);
    EXPECT_EQ(saved(b), "bacb");
    b.tags.addAll(std::vector<Tag>{ tags[3], tags[0] });
    EXPECT_EQ(saved(b), "bacbda");
    EXPECT_THROW(b.tags.removeAt(0), std::logic_error);
    inData([&] { b.tags.resolveDeepLink(); });
    EXPECT_EQ(b.tags.removeAt(0).label.get(), "b");
    EXPECT_EQ(saved(b), "acbda");
    b.tags.clear();
    EXPECT_EQ(saved(b), "");
}

TEST_F(ListFieldTest, unObjetQuiARecuSonIdPrendSaPlaceDansUneListeLueSansSesObjets) {
    Book b = light();
    inData([&] { tags[1].id = 77; tags[1].save(true); });
    b.tags.add(tags[1]);
    EXPECT_EQ(b.tags.ids(), (KeysType{ -tags[0]._id.get(), -tags[2]._id.get(), 77 }));
    EXPECT_EQ(saved(b), "acb");
}

/* Chaque objet sait qui le cite (`linkers`) : quand le serveur lui donne son id, ceux qui le citaient par sa clé locale sont corrigés. */
class WhoLinksTest : public TModelerTest {
protected:
    /** Ceux qui citent cet auteur, tels que la base les connaît. */
    static Textes citing(const Author& a) {
        return inData([&] {
            Textes r;
            const Author now = Author::tms.get(a._id.get());        // nommé : Visual Studio détruit trop tôt un objet passager dont on parcourt une liste héritée
            for (const Tlinker& l : now.linkers) r.push_back(l.field.get() + " " + Book::tms.get(l.fk.get()).title.get());
            return r;
        });
    }
};

TEST_F(WhoLinksTest, unObjetLuParUneFusionGardeCeuxQuiLeCitent) {
    Author alice = author("Alice");
    inData([&] { alice.save(); book("un", alice).save(); book("deux", alice).save(); });
    auto [un, again] = inData([] { return Book::tms.merge(Author::tms, [](auto& b, auto&) { return b.title == "un"; }).first(); });
    inData([&] { book("trois", again).save(); });
    EXPECT_EQ(citing(alice), (Textes{ "author un", "author deux", "author trois" }));
    const int noted = inData([] { return Tlinker::tms.size(); });
    inData([&, &un = un] { for (int i = 0; i < 3; i++) un.save(); for (Book& b : Book::tms.all()) b.save(); });
    EXPECT_EQ(citing(alice), (Textes{ "author un", "author deux", "author trois" })) << "enregistrer encore ne note rien de plus";
    EXPECT_EQ(inData([] { return Tlinker::tms.size(); }), noted);
}

TEST_F(WhoLinksTest, deuxCopiesDunObjetCiteesLuneApresLautre) {
    Author alice = author("Alice");
    inData([&] { alice.save(); });
    const Author a = inData([&] { return Author::tms.get(alice._id.get()); }), b = inData([&] { return Author::tms.get(alice._id.get()); });
    inData([&] { book("par a", a).save(); book("par b", b).save(); book("encore a", a).save(); });
    EXPECT_EQ(citing(alice), (Textes{ "author par a", "author par b", "author encore a" }));
    std::vector<Book> two = { book("x", a), book("y", b) };
    inData([&] { Book::tms.save(two); });
    EXPECT_EQ(citing(alice), (Textes{ "author par a", "author par b", "author encore a", "author x", "author y" }));
}

TEST_F(WhoLinksTest, unObjetConnuSeulementParSonIdDuServeur) {
    Author alice = author("Alice", 41, 4.5, false);
    alice.id = 501;
    inData([&] { alice.save(); });
    Author known, fresh;
    known.id = 501;
    fresh.id = 777;
    fresh.name = "Bob";
    inData([&] { book("un", known).save(); book("neuf", fresh).save(); });
    const Author kept = inData([&] { return Author::tms.get(alice._id.get()); });
    EXPECT_EQ(kept.name.get(), "Alice") << "sa ligne n'est pas remplacée";
    EXPECT_EQ(kept.age.get(), 41);
    EXPECT_EQ(kept.rating.get(), 4.5);
    EXPECT_FALSE(kept.active.get());
    EXPECT_EQ(citing(alice), (Textes{ "author un" }));
    EXPECT_EQ(inData([] { return Book::tms.first().author->name.get(); }), "Alice");
    EXPECT_EQ(inData([] { return Author::tms.getById(777).name.get(); }), "Bob") << "inconnu dans la base : enregistré, comme avant";
}

TEST_F(WhoLinksTest, quandLeServeurDonneSonIdCeuxQuiCitaientLObjetSontCorriges) {
    Author alice = author("Alice");
    Tag sql = tag("sql"), web = tag("web");
    inData([&] {
        alice.save(); sql.save(); web.save();
        Book un = book("un", alice), deux = book("deux", alice);
        un.tags = std::vector<Tag>{ sql, web };
        deux.tags = std::vector<Tag>{ web };
        un.save(); deux.save();
    });
    // Ce que fait TBridge avec la réponse du serveur.
    const auto served = [](auto& known, std::int64_t id) {
        using T = std::decay_t<decltype(known)>;
        const T now = T::tms.get(known._id.get());
        T answer = known;
        answer.id = id;
        answer._state = now._state;
        answer.linkers = now.linkers;
        T::tms.save(true, answer);
        answer.notifyLinks();
    };
    inData([&] { served(alice, 900); served(sql, 31); });
    const auto books = inData([] { return Book::tms.all(); });
    EXPECT_EQ(of(books, [](auto& b) { return b.author.dep(); }), (std::vector<std::int64_t>{ 900, 900 }));
    EXPECT_EQ(of(books, [](auto& b) { const KeysType k = b.tags.ids(); return std::set<std::int64_t>(k.begin(), k.end()); }), (std::vector<std::set<std::int64_t>>{ { 31, -web._id.get() }, { -web._id.get() } }));
    EXPECT_EQ(citing(alice), (Textes{ "author un", "author deux" }));
}

TEST_F(WhoLinksTest, cinqCentsLivresDunAuteurEnUnEnregistrement) {
    Author alice = author("Alice");
    inData([&] {
        alice.save();
        std::vector<Book> all;
        for (int i = 0; i < 500; i++) all.push_back(book("n° " + std::to_string(i), alice));
        Book::tms.save(all);
    });
    EXPECT_EQ(inData([&] { return Author::tms.get(alice._id.get()).linkers.size(); }), 500);
    EXPECT_EQ(citing(alice).back(), "author n° 499");
}

TEST_F(WhoLinksTest, lireUnObjetNeLitPasCeuxQuiLeCitent) {
    auto driver = std::make_unique<Ecoute>();
    std::vector<std::string>& asked = driver->asked;
    autreBase(Jar().clazz().getPackage(), std::move(driver));
    inData([] {
        Shelf shelf;
        shelf.name = "étagère";
        shelf.save();
        std::vector<Jar> all(60);
        for (int n = 0; n < 60; n++) { all[n].label = "bocal " + std::to_string(n); all[n].shelf = shelf; }
        Jar::tms.save(all);
    });
    asked.clear();
    Jar jar = inData([] { return Jar::tms.last(); });
    EXPECT_EQ(jar.shelf->name.get(), "étagère");
    EXPECT_EQ(asked.size(), 2u) << "le bocal et son étagère";
    EXPECT_TRUE(jar.shelf->linkers.unread()) << "ceux qui citent l'étagère ne sont pas lus avec elle";
    asked.clear();
    inData([&] { jar.save(); });
    EXPECT_EQ(std::count_if(asked.begin(), asked.end(), [](const std::string& q) { return q.find("FROM " + Shelf::tms.name()) != std::string::npos; }), 0) << "déjà noté : l'étagère n'est pas relue";
    const Textes labels = inData([&] { return of(jar.shelf->linkers.get(), [](auto& l) { return Jar::tms.get(l.fk.get()).label.get(); }); });
    ASSERT_EQ(labels.size(), 60u) << "lus quand on les demande";
    EXPECT_EQ(labels.front(), "bocal 0");
    EXPECT_EQ(labels.back(), "bocal 59");
}
