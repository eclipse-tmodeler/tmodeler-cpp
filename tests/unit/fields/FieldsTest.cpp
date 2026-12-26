/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "support/TestApp.h"

using namespace essais;

/* Un modèle écrit comme en 1.0.0 : `init<…>()`, et des champs déclarés dans la partie publique. */
class OldPost : public TModel<OldPost> {
    TM_SCHEMA(OldPost, "ai.tambo.tmodeler.samples", TF(title), TF(author), TF(sentAt), TF(edited))
public:
    TextField title = init<TextField>().defaults("").len(150).notNull();
    ModelField<Author> author = init<ModelField<Author>>().onDelete(TF::SET_NULL);
    TimeField sentAt = init<TimeField>().format(TF::DATE_TIME);
    BoolField edited = init<BoolField>().defaults(false);
    int postId() const { return key().get(); }
};
TM_MANAGER(OldPost)

class OldShelf : public TModel<OldShelf> {
    TM_SCHEMA(OldShelf, "ai.tambo.tmodeler.samples", TF(name))
    TextField name;
};
TM_MANAGER(OldShelf)

/* Les options d'un champ, à la suite de sa déclaration : `.unique()`, `.defaults(0)`, `.notNull()`… (voir `samples/Models.h`). */
class FieldOptionsTest : public TModelerTest {};

TEST_F(FieldOptionsTest, uneValeurParDefautEstEnregistree) {
    const Author saved = inData([] { return Author(Author().save([](auto& a) { a.name = "Alice"; a.email = "alice@example.com"; })); });
    const Author back = inData([&] { return Author::tms.get(saved._id.get()); });
    EXPECT_EQ(back.age.get(), 0);
    EXPECT_TRUE(back.active.get());
    Book b;
    b.title = "Sans statut";
    inData([&] { b.save(); });
    EXPECT_EQ(inData([&] { return Book::tms.get(b._id.get()); }).status.get(), Status::DRAFT);
}

TEST_F(FieldOptionsTest, uneValeurDonneeRemplaceLeDefaut) {
    Author a = author("Alice", 18, 3.0, false);
    inData([&] { a.save(); });
    const Author back = inData([&] { return Author::tms.get(a._id.get()); });
    EXPECT_EQ(back.age.get(), 18);
    EXPECT_FALSE(back.active.get());
}

/* Chaque essai enregistre un objet puis le RELIT : la valeur a fait l'aller et le retour dans SQLite. */
class ScalarFieldsTest : public TModelerTest {
protected:
    template <class T>
    static T again(T& v) { return inData([&] { v.save(); return T::tms.get(v._id.get()); }); }
};

TEST_F(ScalarFieldsTest, texteNombresBooleenEnumeration) {
    Author a = author("Alice", 42, 4.25, false);
    a.name = "Zoé d'Arc";
    const Author back = again(a);
    EXPECT_EQ(back.name.get(), "Zoé d'Arc");
    EXPECT_EQ(back.age.get(), 42);
    EXPECT_EQ(back.rating.get(), 4.25);
    EXPECT_FALSE(back.active.get());
    Book b = book("TModeler", 100, Status::PUBLISHED);
    EXPECT_EQ(again(b).status.get(), Status::PUBLISHED);
}

TEST_F(ScalarFieldsTest, uneDateEtSonHeure) {
    Note n;
    n.at = LocalDateTime{ 2026, 10, 19, 14, 30 };
    const LocalDateTime back = again(n).at.get();
    EXPECT_EQ(back, (LocalDateTime{ 2026, 10, 19, 14, 30 }));
    EXPECT_EQ(back.toString(), "2026-10-19T14:30");
}

TEST_F(ScalarFieldsTest, lHeureDiciEtLHeureUniverselle) {
    const std::time_t t = std::time(nullptr);
    std::tm here = *std::localtime(&t), there = *std::gmtime(&t);
    here.tm_isdst = there.tm_isdst = 0;
    const double apart = std::difftime(std::mktime(&here), std::mktime(&there));
    const auto between = [](const LocalDateTime& a, const LocalDateTime& b) { return (a.day == b.day ? 0 : (a > b ? 86400 : -86400)) + (a.hour - b.hour) * 3600 + (a.minute - b.minute) * 60 + a.second - b.second; };
    EXPECT_NEAR(between(TimeField::now(), TimeField::utc()), apart, 2);
}

TEST_F(ScalarFieldsTest, unObjetJson) {
    Note n;
    n.payload = Json{ { "lang", "fr" }, { "level", 3 } };
    const Json back = again(n).payload.get();
    EXPECT_EQ(back["lang"], "fr");
    EXPECT_EQ(back["level"], 3);
}

TEST_F(ScalarFieldsTest, lesChampsSontIndependantsDunObjetALautre) {
    Author a = author("Alice", 20), b = author("Bob", 50);
    EXPECT_EQ(again(a).age.get(), 20);
    EXPECT_EQ(again(b).age.get(), 50);
    EXPECT_LT(a.age.get(), b.age.get());
}

TEST_F(FieldOptionsTest, unModeleEcritCommeEnVersion1) {
    Author a = author("Alice");
    OldPost post;
    post.title = "Bonjour";
    inData([&] { a.save(); post.author = a; post.save(); });
    const OldPost back = inData([&] { return OldPost::tms.getByKey(post.postId()); });
    EXPECT_EQ(back.title.get(), "Bonjour");
    EXPECT_FALSE(back.edited.get());
    EXPECT_EQ(back.author.ref(), a._id.get());
    EXPECT_EQ(back.author.dep(), -a._id.get());
    EXPECT_EQ(inData([&] { return back.author.get().name.get(); }), "Alice");
    inData([&] { a.del(); });
    EXPECT_FALSE(inData([&] { return OldPost::tms.getByKey(post.postId()); }).author.exists()) << "SET_NULL";
}

TEST_F(FieldOptionsTest, refRendLaCleDiciMemeQuandLObjetEstAuServeur) {
    Author a = author("Alice"), autre = author("Bob");
    inData([&] { autre.save(); a.save(); a.id = 900; a.save(); });
    OldPost post, seul;
    post.title = "Bonjour"; seul.title = "Sans auteur";
    inData([&] { post.author = a; post.save(); seul.save(); });
    const OldPost back = inData([&] { return OldPost::tms.getByKey(post.postId()); });
    EXPECT_EQ(back.author.dep(), 900);
    EXPECT_EQ(inData([&] { return back.author.ref(); }), a._id.get());
    EXPECT_EQ(inData([&] { return OldPost::tms.getByKey(seul.postId()); }).author.ref(), 0);
}

TEST_F(FieldOptionsTest, demanderLesChampsDunModelePrepareSaTable) {
    EXPECT_FALSE(OldShelf::tms.fieldsKeys().empty());        // écriture de la 1.0.0 : l'application pose ensuite ses propres index
    EXPECT_EQ(vuDehors(*Author::tms.db(), "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'ai_tambo_tmodeler_samples_OldShelf'"), 1);
}
