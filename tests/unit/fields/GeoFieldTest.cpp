/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <cstdlib>
#include <filesystem>
#include <regex>

#include <db/TspatialiteDriver.h>
#include <scheduler/TFlowX.h>
#include "samples/Places.h"
#include "support/TestApp.h"

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetDllDirectoryA(const char*);
#endif

using namespace essais;

/* Une forme dans un modèle : comment la requête s'écrit, puis de vraies questions à SpatiaLite quand il est installé. */

namespace {

/** Note les questions, et ne répond rien à celles qui parlent de formes : la base des essais ne sait pas les calculer. */
class Muette : public Ecoute {
public:
    using Ecoute::executeQuery;
    bool executeQuery(const std::string& sql, const std::vector<Tany>& values, const Each& each) override {
        if (sql.find("ST_") == std::string::npos && sql.find("AsText") == std::string::npos) return TsqliteDriver::executeQuery(sql, values, each);
        asked.push_back(sql);
        return true;
    }
};

std::string court(std::string sql) {
    const auto swap = [&](const std::string& a, const std::string& b) { for (std::size_t i; (i = sql.find(a)) != std::string::npos;) sql.replace(i, a.size(), b); };
    swap(City::tms.name(), "City");
    swap(Stop::tms.name(), "Stop");
    swap("  ", " ");
    swap(" ,", ",");
    swap(" )", ")");
    return sql.substr(0, sql.find_last_not_of(" ;") + 1);
}

} // namespace

class GeoFieldTest : public TModelerTest {
protected:
    static Muette& driver() {
        static Muette* d = [] {
            auto made = std::make_unique<Muette>();
            Muette* it = made.get();
            journal([&] {
                autreBase(Stop().clazz().getPackage(), std::move(made));
                inData([] { Stop::tms.ready(); City::tms.ready(); });
            });
            return it;
        }();
        d->asked.clear();
        return *d;
    }
};

TEST_F(GeoFieldTest, lArretLePlusProcheDeChaqueVille) {
    Muette& d = driver();
    const Spot here(9.7, 4.05);
    TFlowX f = TFlowX(20).from(City::tms).merge(Stop::tms, [&](auto& s, auto& stop) { s.order = +stop.position.distance(here); s.size = 1; return stop.name != "dépôt"; });
    std::atomic<bool> done{ false };
    f.load(nullptr, [&](const std::vector<TFlowX::Row>&) { done = true; });
    ASSERT_TRUE(awaitUntil([&] { return done.load(); }));
    ASSERT_EQ(d.asked.size(), 1u);
    const std::string sql = court(d.asked[0]), distance = "ST_Distance(t1.position, ST_GeomFromText('POINT(9.7 4.05)', 4326))";
    EXPECT_NE(sql.find(", AsText(t1.position) AS position"), std::string::npos) << sql;
    EXPECT_NE(sql.find(", " + distance + " AS __distance FROM City t0 INNER JOIN Stop t1 ON t1._id IN (SELECT t1._id FROM Stop t1 WHERE (t1.city = t0.id OR t1.city = -t0._id)"
        " AND t1.name != 'dépôt' ORDER BY " + distance + " ASC, t1._id ASC LIMIT 1 OFFSET 0)"), std::string::npos) << sql;
    const std::string end = "ORDER BY __distance ASC, t0._id ASC, t1._id ASC LIMIT 20";
    EXPECT_EQ(sql.substr(sql.size() - std::min(sql.size(), end.size())), end) << sql;
}

TEST_F(GeoFieldTest, uneFormeNeSeRegroupePas) {
    driver();
    EXPECT_EQ(errorIn(Stop::tms, [] { Stop::tms.distinct([](auto& s) { return s.position; }); }).message, "Stop.position : ce champ ne peut pas servir ici");
}

TEST_F(GeoFieldTest, uneBaseSansFormesLeDit) {
    const std::string dit = journal([] {
        autreBase(District().clazz().getPackage());
        inData([] { District::tms.ready(); });
    });
    EXPECT_NE(dit.find("cette base ne sait pas ranger une forme (zone)"), std::string::npos) << dit;
}

TEST_F(GeoFieldTest, laValeurDUnChampSeLitSousSaClasse) {
    Stop s;
    EXPECT_FALSE(s.position.exists());
    EXPECT_TRUE(s.position.get().isNull());
    s.position = Spot(9.7, 4.05);
    const Spot at = s.position;
    EXPECT_EQ(at, Spot(9.7, 4.05));
    s.position = "LINESTRING(0 0, 3 4)";
    EXPECT_EQ(s.position.get().asLine().length(), 5);
    s.position.set(Spot(1, 2));
    EXPECT_EQ(cellText(s.position.getValue()), "POINT(1.0 2.0)");
    EXPECT_THROW(s.position = Spot(1, 2).buffered(3), std::invalid_argument) << "une forme élargie se compare, elle ne se range pas";
}

// ---------------------------------------------------------------- avec le vrai SpatiaLite

class SpatialiteTest : public TModelerTest {
protected:
    static bool installe() {
        static const bool ok = [] {
#ifdef _WIN32
            const char* dir = std::getenv("TMODELER_SPATIALITE");
            const std::string at = dir ? dir : "D:/Pro/TLibs/TModeler/cpp/TModeler/bin/msvc";
            if (!std::filesystem::exists(at + "/mod_spatialite.dll")) return false;
            SetDllDirectoryA(at.c_str());                          // jusqu'à la fin : une base rouverte recharge le module
#endif
            const std::string dit = journal([] { base() = autreBase(District().clazz().getPackage(), std::make_unique<TspatialiteDriver>()); });
            return dit.find("SpatiaLite introuvable") == std::string::npos;
        }();
        return ok;
    }
    static std::shared_ptr<Tdb>& base() { static std::shared_ptr<Tdb> b; return b; }

    void seed() override {
        if (!installe()) return;
        TModeler::start().connect(base());
        inData([] {
            District::tms.clear();
            const auto add = [](const std::string& name, double x, double y) {
                District d;
                d.name = name;
                d.zone = Polygon(Spot(x, y), Spot(x + 10, y), Spot(x + 10, y + 10), Spot(x, y + 10));
                d.road = Line(Spot(x, y), Spot(x + 6, y + 8));
                d.center = Spot(x + 5, y + 5);
                d.save();
            };
            add("Akwa", 0, 0);
            add("Bali", 20, 0);
            add("Deido", 5, 5);
        });
    }
    template <class F>
    static std::string noms(F f) { return inData([&] { std::string r; for (const District& d : District::tms.filter(f)) r += (r.empty() ? "" : " ") + d.name.get(); return r; }); }
};

TEST_F(SpatialiteTest, uneFormeRangeeSeRelit) {
    if (!installe()) GTEST_SKIP() << "SpatiaLite n'est pas sur ce PC";
    const District d = inData([] { return District::tms.filter([](auto& x) { return x.name == "Bali"; }).first(); });
    EXPECT_EQ(d.zone.get().toString(), "POLYGON((20.0 0.0, 30.0 0.0, 30.0 10.0, 20.0 10.0, 20.0 0.0))");
    EXPECT_EQ(d.road.get().asLine().length(), 10);
    EXPECT_EQ(d.center.get().asSpot(), Spot(25, 5));
}

TEST_F(SpatialiteTest, lesQuestionsSurLesFormes) {
    if (!installe()) GTEST_SKIP() << "SpatiaLite n'est pas sur ce PC";
    EXPECT_EQ(noms([](auto& d) { return d.zone.contains(Spot(2, 2)); }), "Akwa");
    EXPECT_EQ(noms([](auto& d) { return d.zone.contains(Spot(7, 7)); }), "Akwa Deido");
    EXPECT_EQ(noms([](auto& d) { return !d.zone.contains(Spot(7, 7)); }), "Bali");
    const Rect cadre(Spot(-1, -1), Spot(12, -1), Spot(12, 12), Spot(-1, 12));
    EXPECT_EQ(noms([&](auto& d) { return d.zone.inside(cadre); }), "Akwa");
    EXPECT_EQ(noms([&](auto& d) { return d.center.inside(cadre); }), "Akwa Deido");
    EXPECT_EQ(noms([&](auto& d) { return d.zone.intersectsOpt(cadre) && d.name != "Akwa"; }), "Deido");
    EXPECT_EQ(noms([](auto& d) { return d.center == Spot(25, 5); }), "Bali");
    EXPECT_EQ(noms([](auto& d) { return d.center != Spot(25, 5); }), "Akwa Deido");
}

TEST_F(SpatialiteTest, lesCalculsSurLesFormes) {
    if (!installe()) GTEST_SKIP() << "SpatiaLite n'est pas sur ce PC";
    EXPECT_EQ(noms([](auto& d) { return d.center.distance(Spot(5, 5)) < 8; }), "Akwa Deido");
    EXPECT_EQ(noms([](auto& d) { return d.center.distance(Spot(26, 5)) == 1; }), "Bali");
    EXPECT_EQ(noms([](auto& d) { return d.zone.area() >= 100 && d.road.length() == 10; }), "Akwa Bali Deido");
    EXPECT_EQ(noms([](auto& d) { return d.center.xCoord() > 8; }), "Bali Deido");
    const auto proches = inData([] { return of(District::tms.order([](auto& d) { return +d.center.distance(Spot(24, 5)); }), [](auto& d) { return d.name.get(); }); });
    EXPECT_EQ(proches, (Textes{ "Bali", "Deido", "Akwa" }));
}

TEST_F(SpatialiteTest, deplacerUneForme) {
    if (!installe()) GTEST_SKIP() << "SpatiaLite n'est pas sur ce PC";
    inData([] {
        District d = District::tms.filter([](auto& x) { return x.name == "Akwa"; }).first();
        d.center = Spot(100, 100);
        d.save();
        District vide;
        vide.name = "sans forme";
        vide.save();
    });
    EXPECT_EQ(noms([](auto& d) { return d.center.distance(Spot(100, 100)) < 1; }), "Akwa");
    EXPECT_EQ(noms([](auto& d) { return d.zone == nullptr; }), "sans forme");
    EXPECT_EQ(noms([](auto& d) { return d.zone != nullptr; }), "Akwa Bali Deido");
}

namespace samples {
TM_MANAGER(City) TM_MANAGER(Stop) TM_MANAGER(District)
}
