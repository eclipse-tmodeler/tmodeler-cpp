/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <map>
#include <mutex>
#include <thread>

#include "support/TestApp.h"

using namespace essais;

/* `save()` : l'objet, son état et ses liens sont écrits en une seule fois, tout ou rien. */
class SaveTest : public TModelerTest {
protected:
    static std::int64_t outside(const std::string& sql) { return vuDehors(*Author::tms.db(), sql); }
    static int states() { return inData([] { return Tstate::tms.size(); }); }
};

TEST_F(SaveTest, unEnregistrementRefuseNeLaisseRienDerriereLui) {
    Author alice = author("Alice"), copy = author("Alice");             // même adresse : elle est unique
    inData([&] { alice.save(); });
    const int before = states();
    journal([&] { EXPECT_EQ(inData([&] { return copy.save(); }), 0); });
    EXPECT_FALSE(copy.isCreated()) << "un objet refusé reste un objet neuf";
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 1);
    EXPECT_EQ(states(), before) << "son état n'est pas resté dans la base";
    copy.email = "alice2@example.com";
    EXPECT_EQ(inData([&] { return copy.save(); }), 1);
    const Author read = inData([&] { return Author::tms.getByKey(copy._id.get()); });
    EXPECT_EQ(read.email.get(), "alice2@example.com");
    EXPECT_TRUE(read._state.available()) << "son état est enregistré avec lui";
}

TEST_F(SaveTest, uneModificationRefuseeLaisseLaLigneCommeElleEtait) {
    Author alice = author("Alice"), bob = author("Bob");
    inData([&] { Author::tms.save(alice, bob); });
    bob.name = "Robert";
    bob.email = alice.email.get();
    journal([&] { EXPECT_EQ(inData([&] { return bob.save(); }), 0); });
    const Author read = inData([&] { return Author::tms.getByKey(bob._id.get()); });
    EXPECT_EQ(read.name.get(), "Bob");
    EXPECT_EQ(read.email.get(), "bob@example.com");
}

TEST_F(SaveTest, uneListeEstEnregistreeEntiereOuPasDuTout) {
    std::vector<Author> list = { author("Alice"), author("Bob"), author("Alice") };
    journal([&] { EXPECT_EQ(inData([&] { return Author::tms.save(list); }), 0); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 0);
    for (const Author& a : list) EXPECT_FALSE(a.isCreated());
}

TEST_F(SaveTest, lesAbonnesSontPrevenusQuandToutEstDansLaBase) {
    const auto seen = std::make_shared<std::vector<std::int64_t>>();
    const auto watching = std::make_shared<bool>(true);
    Tag::tms.onChange([=](const KeysType&) { if (*watching) seen->push_back(outside("SELECT COUNT(*) FROM " + Tag::tms.name())); });
    inData([] { tag("neuf").save(); });
    ASSERT_FALSE(seen->empty());
    EXPECT_EQ(seen->back(), 1) << "un autre programme voit déjà la ligne";
    inData([] { Tag::tms.clear(); });
    EXPECT_EQ(seen->back(), 0) << "la table vidée est de nouveau là quand on est prévenu";
    seen->clear();
    inData([] { tag("après").save(); });
    EXPECT_FALSE(seen->empty()) << "vider une table garde ses abonnés";
    *watching = false;
}

TEST_F(SaveTest, unRefusNePrevientPersonne) {
    inData([] { author("Alice").save(); });
    const auto calls = std::make_shared<int>(0);
    const auto watching = std::make_shared<bool>(true);
    Author::tms.onChange([=](const KeysType&) { if (*watching) ++*calls; });
    journal([] { inData([] { author("Alice").save(); }); });
    EXPECT_EQ(*calls, 0);
    *watching = false;
}

TEST_F(SaveTest, plusieursEnregistrementsGroupesSontAnnulesEnsemble) {
    EXPECT_THROW(TdbAtomic::once([] { tag("un").save(); author("Alice").save(); throw TdbRefused("essai"); }), TdbRefused);
    EXPECT_EQ(inData([] { return Tag::tms.size() + Author::tms.size(); }), 0);
    EXPECT_FALSE(TdbAtomic::isOpen());
}

TEST_F(SaveTest, uneTableCreeePendantUnEnregistrementAnnuleEstToujoursLa) {
    const std::shared_ptr<Tdb> db = Tag::tms.db();
    db->dropTable(Tag::tms.name(), {});
    EXPECT_THROW(TdbAtomic::once([] { tag("un").save(); throw TdbRefused("essai"); }), TdbRefused);
    EXPECT_TRUE(db->tableExists(Tag::tms.name()));
    inData([] { tag("deux").save(); });
    EXPECT_EQ(inData([] { return of(Tag::tms.all(), [](auto& t) { return t.label.get(); }); }), (Textes{ "deux" }));
}

TEST_F(SaveTest, plusieursFilsEnregistrentEnMemeTemps) {
    std::vector<std::vector<Tag>> all(6);
    for (int t = 0; t < 6; t++) for (int i = 0; i < 25; i++) all[t].push_back(tag("fil " + std::to_string(t) + ", " + std::to_string(i)));
    std::vector<std::string> errors;
    std::mutex lock;
    std::vector<std::thread> threads;
    for (auto& list : all) threads.emplace_back([&] {
        try { for (Tag& t : list) t.save(); }
        catch (const std::exception& e) { const std::lock_guard<std::mutex> g(lock); errors.push_back(e.what()); }
    });
    for (std::thread& t : threads) t.join();
    EXPECT_EQ(errors, Textes{});
    std::map<std::int64_t, std::string> rows;
    for (const Tag& t : inData([] { return Tag::tms.all(); })) rows[t._id.get()] = t.label.get();
    EXPECT_EQ(rows.size(), 150u);
    for (const auto& list : all) for (const Tag& t : list) EXPECT_EQ(rows[t._id.get()], t.label.get()) << "chaque objet a la clé de sa propre ligne";
}

TEST_F(SaveTest, unObjetEtSesLiensSEcriventEnsemble) {
    Author alice = author("Alice");
    inData([&] { alice.save(); });
    Book novel = book("Roman", alice);
    inData([&] { novel.save(); });
    EXPECT_EQ(inData([&] { return Book::tms.getByKey(novel._id.get()).author->name.get(); }), "Alice");
    EXPECT_EQ(outside("SELECT COUNT(*) FROM " + Book::tms.name() + " WHERE _state IS NULL"), 0);
}
