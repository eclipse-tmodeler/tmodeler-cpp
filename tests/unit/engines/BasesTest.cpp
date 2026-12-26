/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <cctype>

#include <extension/intelligence/TAiEngine.h>
#include <extension/security/TSecurityEngine.h>
#include <extension/synchronization/TSyncEngine.h>
#include "samples/Session.h"
#include "support/TestApp.h"

using namespace essais;

/* Une application change de base en route (nouvelle session, nouvelle version) : ses modèles y travaillent aussitôt, et leurs abonnés suivent. */
class BasesTest : public TModelerTest {
protected:
    static std::shared_ptr<Tdb> base() { return autreBase(Jar().clazz().getPackage()); }
    static Jar jar(const std::string& label, const Shelf* on = nullptr, std::int64_t id = 0) { Jar j; if (id) j.id = id; j.label = label; if (on) j.shelf = *on; return j; }
    static Shelf shelf(const std::string& name) { Shelf s; s.name = name; return s; }
    static Textes labels() { return inData([] { return of(Jar::tms.all(), [](auto& j) { return j.label.get(); }); }); }
    /** Les deux tables lues ensemble. */
    static Textes onShelf(const std::string& name) {
        return inData([&] { return of(Jar::tms.merge(Shelf::tms, [&](auto&, auto& s) { return s.name == name; }), [](auto& row) { return std::get<0>(row).label.get(); }); });
    }
};

TEST_F(BasesTest, lePremierGesteTrouveSesTablesQuelQuIlSoit) {
    const std::vector<std::pair<Textes, std::function<void()>>> gestes = {
        { { "riz" }, [] { jar("riz").save(); } },
        { { "riz", "mil" }, [] { Jar a = jar("riz"), b = jar("mil"); Jar::tms.save(a, b); } },
        { { "riz" }, [] { Jar a = jar("riz"); Jar::tms.create(a); } },
        { { "riz" }, [] { Jar a = jar("riz", nullptr, 9); Jar::tms.save(true, a); } },          // reçu du serveur
        { {}, [] { Jar::tms.clear(); } },
        { {}, [] { EXPECT_EQ(Jar::tms.size(), 0); } },
        { {}, [] { EXPECT_TRUE(Jar::tms.filter([](auto& j) { return j.label == "riz"; }).empty()); } },
        { {}, [] {} },
    };
    for (std::size_t n = 0; n < gestes.size(); n++) {
        const auto db = base();
        EXPECT_EQ(db, Jar::tms.db());
        inData(gestes[n].second);
        EXPECT_EQ(labels(), gestes[n].first) << "geste " << n + 1;
    }
}

TEST_F(BasesTest, lesTablesCiteesSontLaAussi) {
    base();
    inData([] { Shelf haut = shelf("haut"); haut.save(); jar("riz", &haut).save(); });
    EXPECT_EQ(onShelf("haut"), (Textes{ "riz" }));
    base();
    EXPECT_EQ(onShelf("haut"), Textes{});
    EXPECT_EQ(inData([] { return Shelf::tms.size(); }), 0);
}

TEST_F(BasesTest, lesAbonnesSuiventEtSontPrevenusUneSeuleFois) {
    const auto seen = std::make_shared<std::vector<KeysType>>();
    const auto watching = std::make_shared<bool>(true);
    Jar::tms.onChange([=](const KeysType& keys) { if (*watching) seen->push_back(keys); });
    for (int i = 1; i <= 3; i++) {
        base();
        seen->clear();
        Jar riz = jar("riz");
        inData([&] { riz.save(); });
        EXPECT_EQ(*seen, (std::vector<KeysType>{ { riz._id.get() } })) << "base " << i;
    }
    *watching = false;
}

TEST_F(BasesTest, lesReglesDuModeleSuivent) {
    for (int i = 1; i <= 2; i++) {
        base();
        Shelf haut = shelf("haut");
        inData([&] { haut.save(); jar("riz", &haut).save(); });
        EXPECT_TRUE(errorIn(Jar::tms, [&] { jar("riz", &haut).save(); })) << "base " << i << " : le même bocal deux fois";
        EXPECT_EQ(labels(), (Textes{ "riz" }));
    }
}

TEST_F(BasesTest, uneBaseRebrancheeRetrouveSesLignesEtSesAbonnes) {
    const auto seen = std::make_shared<int>(0);
    const auto watching = std::make_shared<bool>(true);
    const auto first = base();
    inData([] { jar("riz").save(); });
    const auto second = base();
    inData([] { jar("mil").save(); });
    Jar::tms.onChange([=](const KeysType&) { if (*watching) ++*seen; });        // abonné pendant que la seconde est branchée
    TModeler::start().connect(first);
    EXPECT_EQ(labels(), (Textes{ "riz" }));
    inData([] { jar("sel").save(); });
    EXPECT_EQ(*seen, 1);
    EXPECT_EQ(labels(), (Textes{ "riz", "sel" }));
    TModeler::start().connect(second);
    EXPECT_EQ(labels(), (Textes{ "mil" }));
    *watching = false;
}

/* Les moteurs. TModeler travaille sans aucun moteur externe ; une extension en remplace un en le branchant avant `connect(…)`. */
class EnginesTest : public TModelerTest {
protected:
    TModeler& tm = TModeler::start();
};

TEST_F(EnginesTest, laSynchronisationDeBaseDonneUneConfiguration) { EXPECT_NE(tm.syncEngine().newServerConfig(), nullptr); }

TEST_F(EnginesTest, brancherSonIntelligence) {
    struct Shouting : TAiEngine {
        std::string predict(const std::string& data) override { std::string r = data; for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return r; }
    };
    EXPECT_EQ(TAiEngine().predict("bonjour"), "bonjour");
    EXPECT_EQ(&tm.intelligence(std::make_shared<Shouting>()), &tm);
    EXPECT_EQ(tm.aiEngine().predict("bonjour"), "BONJOUR");
    tm.intelligence(std::make_shared<TAiEngine>());
}

TEST_F(EnginesTest, brancherSaSecurite) {
    const auto engine = std::make_shared<TSecurityEngine>();
    EXPECT_EQ(&tm.security(engine), &tm);
    EXPECT_EQ(&tm.securityEngine(), engine.get());
    struct Guard : TSecurityEngine {
        int asked = 0;
        void authorize(TBaseModel& model) override { TSecurityEngine::authorize(model); asked++; }
    };
    const auto guard = std::make_shared<Guard>();
    Author a;
    tm.security(guard).securityEngine().protect(a);
    tm.securityEngine().authorize(a);
    EXPECT_EQ(guard->asked, 1);
    tm.security(std::make_shared<TSecurityEngine>());
}
