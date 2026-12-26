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
#include <atomic>
#include <thread>

#include "support/Moteur.h"
#include "support/TestApp.h"

using namespace essais;

/* Les règles d'un modèle, et ce que devient un objet quand celui qu'il cite est supprimé. */
class RulesTest : public TModelerTest {
protected:
    void seed() override { inData([] { Visit::tms.clear(); Room::tms.clear(); Clinic::tms.clear(); Branch::tms.clear(); }); }

    static Clinic clinic(const std::string& name, std::int64_t id = 0, std::int64_t beds = 10) { Clinic c; if (id) c.id = id; c.name = name; c.beds = beds; return c; }
    static Room room(const std::string& name, const Clinic& at, std::int64_t id = 0) { Room r; if (id) r.id = id; r.name = name; r.clinic = at; return r; }
    /** Une clinique enregistrée, avec sa salle. */
    static std::pair<Clinic, Room> saved(std::int64_t clinicId = 0, std::int64_t roomId = 0) {
        return inData([&] { Clinic c = clinic("clinique", clinicId); c.save(); Room r = room("salle", c, roomId); r.save(); return std::make_pair(c, r); });
    }
    template <class T>
    static int count() { return inData([] { return static_cast<int>(T::tms.all().size()); }); }
    static bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }
    const std::string refus = "Clinic.beds = 0 : règle beds >= 1";
};

TEST_F(RulesTest, sansOnErrorLApplicationContinueEtLeRefusEstDansLeJournal) {
    bool suite = false;
    const std::string texte = journal([&] { TGate::dataAwait(Clinic::tms, [&] { EXPECT_EQ(clinic("A", 0, 0).save(), 0); suite = true; }); });
    EXPECT_TRUE(suite);
    EXPECT_TRUE(has(texte, refus)) << texte;
    EXPECT_EQ(count<Clinic>(), 0);
}

TEST_F(RulesTest, avecOnErrorLeBlocSArreteAuRefus) {
    bool suite = false;
    const Refus e = errorIn(Clinic::tms, [&] { clinic("A", 0, 0).save(); suite = true; });
    EXPECT_FALSE(suite);
    EXPECT_TRUE(e.regle);
    EXPECT_EQ(e.raisons, (Textes{ refus }));
}

TEST_F(RulesTest, updateEtCreateSuiventLesMemesReglesQueSave) {
    Clinic c = clinic("A"), b = clinic("B", 0, 0);
    inData([&] { c.save(); });
    c.beds = 0;
    EXPECT_EQ(errorIn(Clinic::tms, [&] { c.update(); }).message, refus);
    EXPECT_EQ(errorIn(Clinic::tms, [&] { Clinic::tms.update(c); }).message, refus);
    EXPECT_EQ(errorIn(Clinic::tms, [&] { Clinic::tms.create(b); }).message, refus);
    int n = -1;
    journal([&] { n = inData([&] { return Clinic::tms.create(b); }); });
    EXPECT_EQ(n, 0);
    EXPECT_EQ(inData([] { return of(Clinic::tms.all(), [](auto& v) { return v.beds.get(); }); }), (std::vector<std::int64_t>{ 10 }));
}

TEST_F(RulesTest, onErrorVautPourToutLeBlocEtPourLuiSeul) {
    std::atomic<int> refused{ 0 }, suite{ 0 };
    journal([&] {
        std::vector<std::thread> all;
        for (int n = 0; n < 10; n++) {
            all.emplace_back([&, n] { TGate::dataAwait(TGate::dbName("avec " + std::to_string(n)), [&](const std::exception&) { refused++; }, [] { clinic("A", 0, 0).save(); ADD_FAILURE() << "le bloc devait s'arrêter"; }); });
            all.emplace_back([&, n] { TGate::dataAwait(TGate::dbName("sans " + std::to_string(n)), [&] { clinic("A", 0, 0).save(); suite++; }); });
        }
        for (std::thread& t : all) t.join();
    });
    EXPECT_EQ(refused, 10);
    EXPECT_EQ(suite, 10);
}

TEST_F(RulesTest, unObjetRefuseSEnregistreUneFoisCorrige) {
    Clinic c = clinic("A", 0, 0);
    const int etats = count<Tstate>();
    EXPECT_TRUE(errorIn(Clinic::tms, [&] { c.save(); }));
    EXPECT_FALSE(c.isCreated());
    EXPECT_EQ(count<Tstate>(), etats) << "rien n'est resté dans la base";
    c.beds = 3;
    EXPECT_FALSE(errorIn(Clinic::tms, [&] { c.save(); }));
    EXPECT_EQ(inData([&] { return Clinic::tms.getByKey(c._id.get()).beds.get(); }), 3);
}

TEST_F(RulesTest, citerUnObjetNeVerifiePasSesReglesALui) {
    Clinic c = clinic("reçue", 5, 0);
    const std::string texte = journal([&] { inData([&] { Clinic::tms.save(true, c); }); });
    EXPECT_TRUE(has(texte, "reçu du serveur et gardé")) << texte;
    EXPECT_FALSE(errorIn(Room::tms, [&] { room("salle 1", c).save(); }));
    EXPECT_EQ(count<Room>(), 1);
}

TEST_F(RulesTest, uneRegleQuiPlanteNEmpechePasDEnregistrer) {
    const std::string texte = journal([] { EXPECT_FALSE(errorIn(Visit::tms, [] { Visit v; v.title = "sans salle"; v.save(); })); });
    EXPECT_TRUE(has(texte, "règle salle nommée non vérifiée")) << texte;
    EXPECT_EQ(count<Visit>(), 1);
}

TEST_F(RulesTest, unLotDuServeurNePerdQueLaLigneRefuseeParLaBase) {
    inData([] { clinic("ici", 50).save(); });
    std::vector<Clinic> lot;
    for (const int id : { 51, 52, 50, 53, 54 }) lot.push_back(clinic("reçue " + std::to_string(id), id));          // 50 est déjà là : la base refuse
    const std::string texte = journal([&] { inData([&] { Clinic::tms.save(true, lot); }); });
    EXPECT_EQ(inData([] { return of(Clinic::tms.all(), [](auto& c) { return c.name.get(); }); }), (Textes{ "ici", "reçue 51", "reçue 52", "reçue 53", "reçue 54" }));
    EXPECT_EQ(of(lot, [](auto& c) { return c.isCreated() ? 1 : 0; }), (std::vector<int>{ 1, 1, 0, 1, 1 }));
    EXPECT_TRUE(has(texte, "enregistrement refusé par la base") && has(texte, "UNIQUE")) << texte;
}

// ---------------------------------------------------------------- suppressions

TEST_F(RulesTest, ceQuiPartDansLeMemeGesteNeRetientPersonne) {
    auto [c, r] = saved();
    inData([&, &c = c, &r = r] { Visit v; v.title = "visite"; v.room = r; v.clinic = c; v.save(); });
    EXPECT_EQ(errorIn(Room::tms, [&r = r] { r.del(); }).message, "Room : suppression refusée, encore cité par Visit.room (1 ligne)");
    EXPECT_EQ(count<Room>(), 1);
    EXPECT_FALSE(errorIn(Clinic::tms, [&c = c] { c.del(); })) << "la salle et la visite partent toutes les deux";
    EXPECT_EQ(count<Clinic>() + count<Room>() + count<Visit>(), 0);
}

TEST_F(RulesTest, unRefusNeLaisseAucuneMarqueSurLObjet) {
    auto [c, r] = saved(60, 61);
    inData([&r = r] { Visit v; v.title = "visite"; v.room = r; v.save(); });
    EXPECT_TRUE(errorIn(Room::tms, [&r = r] { r.del(); }).regle);
    EXPECT_TRUE(r.exists());
    EXPECT_TRUE(inData([] { return Room::tms.getById(61).exists(); }));
}

TEST_F(RulesTest, unObjetDejaAuServeurEstMarquePuisPartQuandLeServeurConfirme) {
    auto [c, r] = saved(70, 71);
    inData([&c = c] { c.del(); });
    EXPECT_FALSE(inData([] { return Clinic::tms.getById(70).exists(); })) << "il attend la réponse du serveur";
    EXPECT_TRUE(inData([] { return Room::tms.getById(71).exists(); })) << "rien ne bouge autour";
    inData([&c = c] { auto all = Clinic::tms.get(KeysType{ c._id.get() }); Clinic::tms.del(true, all); });
    EXPECT_EQ(count<Clinic>() + count<Room>(), 0) << "confirmé : il part avec ce qui le cite";
}

TEST_F(RulesTest, uneSalleConnueDuServeurEstMarqueeQuandSaCliniqueLocalePart) {
    auto [c, r] = saved(0, 81);
    inData([&c = c] { c.del(); });
    EXPECT_EQ(count<Clinic>(), 0);
    EXPECT_FALSE(inData([] { return Room::tms.getById(81).exists(); }));
}

TEST_F(RulesTest, unArbrePartEnEntierEtUnCercleNeTournePasEnRond) {
    std::vector<Branch> all(5);
    const char* names[] = { "tronc", "a", "b", "c", "ailleurs" };
    inData([&] {
        for (int i = 0; i < 5; i++) { all[i].name = names[i]; all[i].save(); }
        for (int i = 1; i <= 3; i++) { all[i].parent = all[i - 1]; all[i].save(); }
        all[0].parent = all[3];
        all[0].save();
        all[1].del();
    });
    EXPECT_EQ(inData([] { return of(Branch::tms.all(), [](auto& b) { return b.name.get(); }); }), (Textes{ "ailleurs" }));
}

TEST_F(RulesTest, lesEtatsPartentAvecLesLignesEtLesAbonnesSontPrevenus) {
    Clinic c = clinic("A");
    std::vector<Room> salles;
    inData([&] { c.save(); for (int i = 1; i <= 5; i++) salles.push_back(room("salle " + std::to_string(i), c)); Room::tms.save(salles); });
    const int etats = count<Tstate>();
    const auto parties = std::make_shared<KeysType>();
    const auto watching = std::make_shared<bool>(true);
    Room::tms.onDelete([=](const KeysType& keys) { if (*watching) parties->insert(parties->end(), keys.begin(), keys.end()); });
    inData([&] { c.del(); });
    *watching = false;
    std::sort(parties->begin(), parties->end());
    EXPECT_EQ(*parties, of(salles, [](auto& r) { return r._id.get(); }));
    EXPECT_EQ(count<Tstate>(), etats - 6);
}

TEST_F(RulesTest, uneAutreBaseResteeOuverteNeComptePlus) {
    auto [c, r] = saved();
    const std::shared_ptr<Tdb> now = Clinic::tms.db();
    // une nouvelle session : les mêmes modèles, dans une autre base
    TModeler::start().connect(Tdb::Builder().driver(std::make_unique<Moteur>()).dbDir(dossier("session")).dbName("session").accept(Author().clazz().getPackage()).accept(Tstate().clazz().getPackage()).start());
    EXPECT_NE(Clinic::tms.db(), now);
    EXPECT_EQ(count<Clinic>(), 0);
    auto [other, salle] = saved();
    EXPECT_EQ(other._id.get(), 1);                          // les clés locales recommencent dans une base neuve
    inData([&other = other] { other.del(); });
    EXPECT_EQ(count<Clinic>() + count<Room>(), 0);
    TModeler::start().connect(now);
    EXPECT_EQ(count<Clinic>(), 1) << "l'ancienne session n'a pas bougé";
    EXPECT_EQ(count<Room>(), 1);
    EXPECT_TRUE(inData([&c = c] { return Clinic::tms.get(c._id.get()).exists(); }));
}

TEST_F(RulesTest, uneTableDontLeModeleNaPasEncoreServiSuitAussi) {
    Clinic c = clinic("A");
    inData([&] { c.save(); });
    const std::shared_ptr<Tdb> db = Clinic::tms.db();
    const auto ancienne = [&](const std::string& nom, const std::string& action) {
        return db->executeSQL("CREATE TABLE " + nom + " (_id INTEGER PRIMARY KEY AUTOINCREMENT, id INTEGER UNIQUE, meta TEXT, state INTEGER, _state INTEGER, linkers TEXT, name TEXT, clinic INTEGER,\n   FOREIGN KEY (clinic) REFERENCES "
            + Clinic::tms.name() + "(id) ON DELETE " + action + ")") && db->executeSQL("INSERT INTO " + nom + " (name, clinic) VALUES ('casier', -" + std::to_string(c._id.get()) + "), ('autre', 999)");
    };
    EXPECT_TRUE(ancienne("ai_tambo_tmodeler_samples_Locker", "CASCADE"));
    EXPECT_TRUE(ancienne("ai_tambo_ancien_Modele", "RESTRICT"));        // un modèle que l'application n'a plus
    db->executeSQL("DROP TABLE IF EXISTS rien");                        // la base relit ses liens, comme au démarrage
    EXPECT_EQ(errorIn(Clinic::tms, [&] { c.del(); }).message, "");
    EXPECT_EQ(inData([] { return of(Locker::tms.all(), [](auto& l) { return l.name.get(); }); }), (Textes{ "autre" }));
    db->executeSQL("DROP TABLE ai_tambo_ancien_Modele");
}
