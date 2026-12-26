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

/* ÉTAPE 1 : démarrer TModeler. Une seule fois, au lancement du programme : `TestApp` (support) le montre en entier. */

class Step1_InitializationTest : public TModelerTest {};

TEST_F(Step1_InitializationTest, unSeulProgramme) { EXPECT_EQ(&TModeler::start(), &TModeler::start()); }

TEST_F(Step1_InitializationTest, lesTablesDesModelesExistent) {
    EXPECT_TRUE(Author::tms.exists());
    EXPECT_TRUE(Book::tms.exists());
}

TEST_F(Step1_InitializationTest, chaqueGestionnaireConnaitSaTable) {
    EXPECT_EQ(Author::tms.name(), "ai_tambo_tmodeler_samples_Author");
    EXPECT_EQ(Book::tms.name(), "ai_tambo_tmodeler_samples_Book");
}

TEST_F(Step1_InitializationTest, uneTableNeuveEstVide) {
    EXPECT_TRUE(inData([] { return Author::tms.isEmpty(); }));
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 0);
}

TEST_F(Step1_InitializationTest, lesMoteursSontLaSansAucuneExtension) {
    TModeler& tm = TModeler::start();
    EXPECT_NE(&tm.syncEngine(), nullptr);
    EXPECT_NE(&tm.securityEngine(), nullptr);
    EXPECT_NE(&tm.aiEngine(), nullptr);
}

/*
 * ÉTAPE 2 : comprendre un modèle.
 *   a.name            le champ    (pour les requêtes : `a.name == "Alice"`)
 *   a.name.get()      sa valeur   (et `a.name = "Alice"` pour l'écrire)
 */

class Step2_ModelsTest : public TModelerTest {};

TEST_F(Step2_ModelsTest, lireEtEcrireLaValeurDunChamp) {
    Author a;
    a.name = "Alice";
    a.age = 30;
    EXPECT_EQ(a.name.get(), "Alice");
    EXPECT_EQ(a.age.get(), 30);
}

TEST_F(Step2_ModelsTest, unChampPeutAvoirUneValeurParDefaut) {
    Author a;
    EXPECT_EQ(a.age.get(), 0);
    EXPECT_TRUE(a.active.get());
    EXPECT_EQ(Book().status.get(), Status::DRAFT);
}

TEST_F(Step2_ModelsTest, unObjetNeufNestPasEncoreEnBase) {
    Author a = author("Alice");
    EXPECT_FALSE(a.isCreated());
    inData([&] { a.save(); });
    EXPECT_TRUE(a.isCreated());
}

TEST_F(Step2_ModelsTest, chaqueModeleRecoitSesDeuxCles) {
    Author a = author("Alice");             // _id : la clé d'ici ; id : celle du serveur, vide tant qu'il ne l'a pas donnée
    inData([&] { a.save(); });
    EXPECT_GT(a._id.get(), 0);
    EXPECT_FALSE(a.isServed());
}

TEST_F(Step2_ModelsTest, deuxObjetsOntDeuxCles) {
    Author a = author("Alice"), b = author("Bob");
    inData([&] { a.save(); b.save(); });
    EXPECT_NE(a._id.get(), b._id.get());
}

/* ÉTAPE 3 : créer, lire, modifier, supprimer. Toujours dans `TGate` : `inData` est sa version qui attend. */

class Step3_CrudTest : public TModelerTest {};

TEST_F(Step3_CrudTest, saveEnregistreUnObjet) {
    inData([] { author("Alice").save(); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 1);
}

TEST_F(Step3_CrudTest, saveAvecUnBlocChangePuisEnregistre) {
    const Author saved = inData([] { return Author(Author().save([](auto& a) { a.name = "Alice"; a.email = "alice@example.com"; })); });
    EXPECT_GT(saved._id.get(), 0);
    EXPECT_EQ(saved.name.get(), "Alice");
}

TEST_F(Step3_CrudTest, createEnregistrePlusieursObjets) {
    inData([] { Author a = author("Alice"), b = author("Bob"), c = author("Carol"); Author::tms.create(a, b, c); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 3);
}

TEST_F(Step3_CrudTest, enregistrerEncoreMetAJour) {
    Author a = author("Alice");
    inData([&] { a.save(); });
    a.name = "Alice 2";
    inData([&] { a.save(); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 1);
    EXPECT_EQ(inData([&] { return Author::tms.get(a._id.get()).name.get(); }), "Alice 2");
}

TEST_F(Step3_CrudTest, lire) {
    std::vector<Author> trois = { author("Alice"), author("Bob"), author("Carol") };
    inData([&] { Author::tms.create(trois); });
    EXPECT_EQ(of(inData([] { return Author::tms.all(); }), [](auto& a) { return a.name.get(); }), (Textes{ "Alice", "Bob", "Carol" }));
    EXPECT_EQ(inData([] { return Author::tms.first(); }).name.get(), "Alice");
    EXPECT_EQ(inData([] { return Author::tms.last(); }).name.get(), "Carol");
    EXPECT_EQ(inData([&] { return Author::tms.get(trois[1]._id.get()); }).name.get(), "Bob");
    EXPECT_TRUE(inData([] { return Author::tms.get(987654); }).isNull());
    EXPECT_FALSE(inData([] { return Author::tms.isEmpty(); }));
    EXPECT_TRUE(inData([] { return Author::tms.isNotEmpty(); }));
}

TEST_F(Step3_CrudTest, updateGardeLaModification) {
    Author a = author("Alice", 30);
    inData([&] { a.save(); });
    a.age = 31;
    inData([&] { a.update(); });
    EXPECT_EQ(inData([&] { return Author::tms.get(a._id.get()); }).age.get(), 31);
}

TEST_F(Step3_CrudTest, delSupprimeUnObjet) {
    Author a = author("Alice"), b = author("Bob");
    inData([&] { a.save(); b.save(); a.del(); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 1);
    EXPECT_TRUE(inData([&] { return Author::tms.get(a._id.get()); }).isNull());
}

TEST_F(Step3_CrudTest, clearVideLaTable) {
    inData([] { Author a = author("Alice"), b = author("Bob"); Author::tms.create(a, b); Author::tms.clear(); });
    EXPECT_TRUE(inData([] { return Author::tms.isEmpty(); }));
}
