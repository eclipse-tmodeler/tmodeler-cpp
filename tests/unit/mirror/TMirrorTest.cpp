/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <chrono>
#include <map>

#include <ms/ext/TMirror.h>
#include "samples/Mirror.h"
#include "support/Moteur.h"
#include "support/TestApp.h"

using namespace essais;

namespace samples {
TM_MANAGER(MirrorSrc) TM_MANAGER(MirrorSame) TM_MANAGER(MirrorDstA) TM_MANAGER(MirrorDstB) TM_MANAGER(MirrorOdd)
TM_MANAGER(MirrorOwner) TM_MANAGER(MirrorLinked) TM_MANAGER(MirrorLinkedCopy)
TM_MANAGER(CMedia) TM_MANAGER(CMediaA) TM_MANAGER(CMediaB) TM_MANAGER(CUser) TM_MANAGER(CUserA) TM_MANAGER(CUserB)
}

/*
 * `TMirror` : copie brute d'une table vers une ou plusieurs tables de même schéma (Media → GoMedia et ChatMedia), sans créer d'objet.
 * Trois bases : src (MirrorSrc, MirrorSame…), a (MirrorDstA, MirrorOdd…), b (MirrorDstB…).
 */
class TMirrorTest : public TModelerTest {
protected:
    static std::map<std::string, TFile>& dirs() {
        static std::map<std::string, TFile> all = [] {
            std::map<std::string, TFile> made;
            const std::string root = dossier("copies");
            const auto app = [&](const std::string& name, const std::string& dbName, const std::string& package) -> TApp& {
                const TFile media(TFile(root), dbName + "-media");
                media.mkdirs();
                made[dbName] = media;
                TApp& a = *new TApp(name);                      // elle vit jusqu'à la fin du programme
                a.db(Tdb::Builder().driver(std::make_unique<Moteur>()).dbDir(root).dbName(dbName).mediaDir(media.path()).accept(package).start());
                return a;
            };
            TModeler::start().connect(app("MirrorSrcApp", "src", MirrorSrc().clazz().getPackage()))
                .connect(app("MirrorAApp", "a", MirrorDstA().clazz().getPackage())).connect(app("MirrorBApp", "b", MirrorDstB().clazz().getPackage()));
            return made;
        }();
        return all;
    }
    static std::vector<const TmsGb*> all() {
        return { &MirrorSrc::tms, &MirrorSame::tms, &MirrorOwner::tms, &MirrorLinked::tms, &MirrorLinkedCopy::tms, &MirrorDstA::tms, &MirrorOdd::tms, &MirrorDstB::tms,
            &CMedia::tms, &CMediaA::tms, &CMediaB::tms, &CUser::tms, &CUserA::tms, &CUserB::tms };
    }
    void seed() override {
        dirs();
        inData([] { for (const TmsGb* t : all()) { t->ready(); t->db()->executeSQL("DELETE FROM " + t->name()); } });
    }
    static void seed(int count) {
        inData([&] {
            for (int i = 1; i <= count; i++) {
                MirrorSrc m;
                m.label = i % 7 == 0 ? "l'apostrophe \"guillemets\" é ü 日本 \n ligne " + std::to_string(i) : "label " + std::to_string(i);
                m.qty = i * std::int64_t(1000000007);
                m.score = i / 3.0;
                m.flag = i % 2 == 0;
                m.payload = Json{ { "n", i }, { "t", "v" + std::to_string(i) } };
                m.save();
            }
        });
    }
    /** Toutes les lignes, telles qu'elles sont dans la base : le genre de chaque valeur compte. */
    static std::vector<std::vector<Tany>> rows(const TmsGb& t) {
        std::vector<std::vector<Tany>> r;
        t.db()->executeQuery("SELECT * FROM " + t.name() + " ORDER BY _id", {}, [&](const Trow& row) {
            r.emplace_back();
            for (int i = 0; i < row.size(); i++) r.back().push_back(row.cell(i));
        });
        return r;
    }
    static void same(const TmsGb& a, const TmsGb& b) { EXPECT_TRUE(rows(a) == rows(b)) << a.name() << " != " << b.name(); }
    static std::size_t count(const TmsGb& t) { return rows(t).size(); }
    template <class F>
    static std::string failure(F f) {
        try { f(); } catch (const std::exception& e) { return e.what(); }
        return "";
    }
    static void put(const std::string& db, const std::string& path, const std::string& text) {
        const TFile f(dirs().at(db), path);
        f.parent().mkdirs();
        f.writeText(text);
    }
    template <class M>
    static void add(const std::string& label, const std::string& doc = "") {
        inData([&] { M m; m.label = label; if (!doc.empty()) m.doc = doc; m.save(); });
    }
};

TEST_F(TMirrorTest, versDeuxBasesDifferentesLignesIdentiques) {
    seed(25);
    EXPECT_EQ(TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms, MirrorDstB::tms), 25);
    EXPECT_EQ(count(MirrorDstA::tms), 25u);
    same(MirrorSrc::tms, MirrorDstA::tms);
    same(MirrorSrc::tms, MirrorDstB::tms);
}

TEST_F(TMirrorTest, lesCopiesSeLisentCommeDHabitude) {
    seed(10);
    mirror(MirrorSrc::tms, MirrorDstA::tms);
    inData([] {
        EXPECT_EQ(MirrorDstA::tms.size(), 10);
        const MirrorDstA first = MirrorDstA::tms.first();
        EXPECT_EQ(first.label.get(), "label 1");
        EXPECT_EQ(first.qty.get(), 1000000007);
        EXPECT_FALSE(first.flag.get());
        EXPECT_EQ(MirrorDstA::tms.filter([](auto& m) { return m.qty == 7 * std::int64_t(1000000007); }).first().label.get(), "l'apostrophe \"guillemets\" é ü 日本 \n ligne 7");
    });
}

TEST_F(TMirrorTest, leRaccourciFaitLaMemeChose) {
    seed(5);
    EXPECT_EQ(mirror(MirrorSrc::tms, MirrorDstA::tms, MirrorDstB::tms), 5);
    same(MirrorSrc::tms, MirrorDstB::tms);
}

TEST_F(TMirrorTest, uneTablePlusGrandeQueLaPage) {
    seed(53);
    EXPECT_EQ(TMirror::options().pageSize(10).from(MirrorSrc::tms).to(MirrorDstA::tms), 53);
    same(MirrorSrc::tms, MirrorDstA::tms);
}

TEST_F(TMirrorTest, unePageJusteEtUnePageDUneLigne) {
    seed(20);
    TMirror::options().pageSize(10).from(MirrorSrc::tms).to(MirrorDstA::tms);
    same(MirrorSrc::tms, MirrorDstA::tms);
    TMirror::options().pageSize(1).from(MirrorSrc::tms).to(MirrorDstB::tms);
    same(MirrorSrc::tms, MirrorDstB::tms);
}

TEST_F(TMirrorTest, uneSourceVideVideLaCible) {
    add<MirrorDstA>("ancien");
    EXPECT_EQ(TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms), 0);
    EXPECT_EQ(count(MirrorDstA::tms), 0u);
}

TEST_F(TMirrorTest, laCibleEstVideeAvantLaCopie) {
    for (int i = 0; i < 4; i++) add<MirrorDstA>("ancien " + std::to_string(i));
    seed(3);
    TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms);
    same(MirrorSrc::tms, MirrorDstA::tms);
}

TEST_F(TMirrorTest, laRelancerNeDoubleRien) {
    seed(12);
    for (int i = 0; i < 3; i++) TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms);
    EXPECT_EQ(count(MirrorDstA::tms), 12u);
    same(MirrorSrc::tms, MirrorDstA::tms);
}

TEST_F(TMirrorTest, dansLaMemeBaseUneSeuleRequete) {
    seed(30);
    EXPECT_EQ(TMirror::from(MirrorSrc::tms).to(MirrorSame::tms), 30);
    same(MirrorSrc::tms, MirrorSame::tms);
}

TEST_F(TMirrorTest, laSourceNEstJamaisModifiee) {
    seed(8);
    const auto before = rows(MirrorSrc::tms);
    TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms, MirrorDstB::tms, MirrorSame::tms);
    EXPECT_TRUE(before == rows(MirrorSrc::tms));
}

TEST_F(TMirrorTest, ensuiteChaqueCopieVitSaVie) {
    seed(5);
    TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms, MirrorDstB::tms);
    add<MirrorDstA>("propre à A");
    add<MirrorSrc>("nouveau");
    inData([] { MirrorDstB m = MirrorDstB::tms.first(); m.label = "modifié en B"; m.save(); });
    EXPECT_EQ(count(MirrorDstA::tms), 6u);
    EXPECT_EQ(count(MirrorDstB::tms), 5u);
    EXPECT_EQ(count(MirrorSrc::tms), 6u);
    inData([] {
        EXPECT_EQ(MirrorSrc::tms.first().label.get(), "label 1");
        EXPECT_EQ(MirrorDstB::tms.first().label.get(), "modifié en B");
    });
}

TEST_F(TMirrorTest, desSchemasDifferentsSontRefuses) {
    seed(3);
    add<MirrorOdd>("intact");
    EXPECT_EQ(failure([] { TMirror::from(MirrorSrc::tms).to(MirrorOdd::tms); }), "TMirror: schémas différents (" + MirrorSrc::tms.name() + " -> " + MirrorOdd::tms.name() + ")");
    EXPECT_EQ(count(MirrorOdd::tms), 1u);
}

TEST_F(TMirrorTest, laMemeSourceEtLaMemeCibleSontRefusees) {
    seed(3);
    EXPECT_EQ(failure([] { TMirror::from(MirrorSrc::tms).to(MirrorSrc::tms); }), "TMirror: source et cible identiques (" + MirrorSrc::tms.name() + ")");
    EXPECT_EQ(count(MirrorSrc::tms), 3u);
}

TEST_F(TMirrorTest, unLienEstGardeTelQuel) {
    inData([] {
        MirrorOwner o1, o2;
        o1.name = "o1"; o1.save();
        o2.name = "o2"; o2.save();
        const auto linked = [](const std::string& title, const MirrorOwner& o) { MirrorLinked l; l.title = title; l.owner = o; l.save(); };
        linked("x", o1);
        linked("y", o2);
        linked("z", o2);
    });
    EXPECT_EQ(TMirror::from(MirrorLinked::tms).to(MirrorLinkedCopy::tms), 3);
    same(MirrorLinked::tms, MirrorLinkedCopy::tms);
    EXPECT_EQ(inData([] { return MirrorLinkedCopy::tms.filter([](auto& l) { return l.title == "z"; }).first().owner->name.get(); }), "o2");
}

TEST_F(TMirrorTest, lesFichiersNeSontPasCopiesDHabitude) {
    put("src", "docs/a.txt", "contenu");
    add<MirrorSrc>("d", "docs/a.txt");
    TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms);
    EXPECT_EQ(count(MirrorDstA::tms), 1u);
    EXPECT_FALSE(TFile(dirs().at("a"), "docs/a.txt").exists());
}

TEST_F(TMirrorTest, withFilesCopieLesFichiersCitesEtEuxSeuls) {
    put("src", "docs/b.txt", "contenu b");
    put("src", "docs/orphelin.txt", "cité par personne");
    add<MirrorSrc>("avec", "docs/b.txt");
    add<MirrorSrc>("sans");
    add<MirrorSrc>("absent", "docs/inexistant.txt");
    TMirror::options().withFiles().from(MirrorSrc::tms).to(MirrorDstA::tms);
    EXPECT_EQ(count(MirrorDstA::tms), 3u);
    EXPECT_EQ(TFile(dirs().at("a"), "docs/b.txt").readText(), "contenu b");
    EXPECT_FALSE(TFile(dirs().at("a"), "docs/orphelin.txt").exists());
    EXPECT_FALSE(TFile(dirs().at("a"), "docs/inexistant.txt").exists());
}

TEST_F(TMirrorTest, withFilesNeRemplacePasUnFichierDejaLa) {
    put("src", "docs/c.txt", "source");
    put("a", "docs/c.txt", "local");
    add<MirrorSrc>("c", "docs/c.txt");
    TMirror::options().withFiles().from(MirrorSrc::tms).to(MirrorDstA::tms);
    EXPECT_EQ(TFile(dirs().at("a"), "docs/c.txt").readText(), "local");
}

TEST_F(TMirrorTest, uneGrosseTableVaVite) {
    const int n = 3000;
    inData([&] { atomic([&] { for (int i = 1; i <= n; i++) { MirrorSrc m; m.label = "m" + std::to_string(i); m.qty = i; m.save(); } }); });
    const auto start = std::chrono::steady_clock::now();
    EXPECT_EQ(TMirror::from(MirrorSrc::tms).to(MirrorDstA::tms, MirrorDstB::tms), n);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    std::cout << "TMirror : " << n << " lignes x 2 bases en " << ms << " ms\n";
    EXPECT_LT(ms, 3000);
    same(MirrorSrc::tms, MirrorDstA::tms);
    same(MirrorSrc::tms, MirrorDstB::tms);
}

TEST_F(TMirrorTest, unModeleCommunCitesLesMediasDeSonApplication) {
    inData([] {
        std::vector<CMedia> ms(4);
        for (std::size_t i = 0; i < ms.size(); i++) { ms[i].label = "m" + std::to_string(i + 1); ms[i].save(); }
        CUser u1, u2;
        u1.name = "u1"; u1.pic = ms[0]; u1.photos = std::vector<CMedia>(ms.begin(), ms.begin() + 3); u1.save();
        u2.name = "u2"; u2.pic = ms[3]; u2.save();
    });
    EXPECT_EQ(mirror(CMedia::tms, CMediaA::tms, CMediaB::tms), 4);
    EXPECT_EQ(mirror(CUser::tms, CUserA::tms, CUserB::tms), 2);
    same(CMedia::tms, CMediaA::tms);
    same(CUser::tms, CUserA::tms);
    same(CUser::tms, CUserB::tms);
    inData([] {
        const CUserA u1 = CUserA::tms.filter([](auto& u) { return u.name == "u1"; }).first();
        EXPECT_EQ(u1.pic->label.get(), "m1");
        EXPECT_EQ(of(u1.photos.get(), [](auto& m) { return m.label.get(); }), (Textes{ "m1", "m2", "m3" }));
        EXPECT_EQ(CUserB::tms.filter([](auto& u) { return u.name == "u2"; }).first().pic->label.get(), "m4");
        CMediaA m = CMediaA::tms.filter([](auto& x) { return x.label == "m1"; }).first();
        m.label = "changé";
        m.save();
        EXPECT_EQ(CMedia::tms.count([](auto& x) { return x.label == "changé"; }), 0);
        EXPECT_EQ(CMediaB::tms.count([](auto& x) { return x.label == "changé"; }), 0);
    });
}
