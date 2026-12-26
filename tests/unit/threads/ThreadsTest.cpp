/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <atomic>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>

#include <extension/synchronization/core/TServerConfigBase.h>
#include <feature/TBand.h>
#include <modeler/TApp.h>
#include "samples/Session.h"
#include "support/TestApp.h"

using namespace essais;
using namespace std::chrono_literals;

namespace {

/** Combien y passent en même temps, au plus. */
struct Peak {
    std::atomic<int> now{ 0 }, most{ 0 };
    void enter() { const int n = ++now; int m = most; while (m < n && !most.compare_exchange_weak(m, n)) {} }
    void leave() { --now; }
    void stay(std::chrono::milliseconds d) { enter(); std::this_thread::sleep_for(d); leave(); }
};

/** S'ouvre quand [n] y sont arrivés. */
class Gate {
public:
    explicit Gate(int n) : _left(n) {}
    void arrive() { { const std::lock_guard<std::mutex> g(_lock); _left--; } _all.notify_all(); }
    bool wait(std::chrono::seconds d = 5s) { std::unique_lock<std::mutex> g(_lock); return _all.wait_for(g, d, [&] { return _left <= 0; }); }
private:
    std::mutex _lock;
    std::condition_variable _all;
    int _left;
};

/** Fait [f] sur [n] fils à la fois, et les attend. */
template <class F>
void together(int n, F f) {
    std::vector<std::thread> all;
    for (int i = 1; i <= n; i++) all.emplace_back([f, i]() mutable { f(i); });
    for (std::thread& t : all) t.join();
}

} // namespace

/*
 * `TGate` : exécuter du code au bon endroit. Toute opération sur les données passe par lui.
 *   data       : sur un fil de travail, sans attendre (en production)
 *   dataAwait  : attend la fin ;   dataResult : attend, et rend une valeur
 */
class TGateTest : public TModelerTest {};

TEST_F(TGateTest, dataTravailleSurUnAutreFil) {
    std::promise<std::thread::id> who;
    TGate::data([&] { who.set_value(std::this_thread::get_id()); });
    EXPECT_NE(who.get_future().get(), std::this_thread::get_id());
}

TEST_F(TGateTest, dataResultRendUneValeurEtDataAwaitAttend) {
    EXPECT_EQ(TGate::dataResult([] { Author a = author("Alice"), b = author("Bob"); Author::tms.create(a, b); return Author::tms.size(); }), 2);
    TGate::dataAwait([] { author("Carol").save(); });
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 3);
}

TEST_F(TGateTest, desBasesDifferentesTravaillentEnParallele) {
    Gate ready(2), met(2);
    for (const char* name : { "base-a", "base-b" }) TGate::data(TGate::dbName(name), [&] { ready.arrive(); if (ready.wait()) met.arrive(); });
    EXPECT_TRUE(met.wait(10s));
}

TEST_F(TGateTest, uneMemeBaseResteEnSerie) {
    Peak p, q, r;
    together(30, [&](int) { TGate::dataAwait(TGate::dbName("base-a"), [&] { p.stay(1ms); }); });
    EXPECT_EQ(p.most, 1);
    // Sans rien, c'est la première base : celle d'un modèle qui n'en choisit pas.
    EXPECT_EQ(Author::tms.db()->dbName, TModeler::start().defaultDbName());
    together(30, [&](int i) { if (i % 2) TGate::dataAwait([&] { q.stay(1ms); }); else TGate::dataAwait(Author::tms, [&] { q.stay(1ms); }); });
    EXPECT_EQ(q.most, 1);
    const auto db = Author::tms.db();
    together(30, [&](int i) { if (i % 2) TGate::dataAwait(*db, [&] { r.stay(1ms); }); else TGate::dataAwait(Author::tms, [&] { r.stay(1ms); }); });
    EXPECT_EQ(r.most, 1);
}

TEST_F(TGateTest, plusieursBasesDemandeesDansDesOrdresDifferentsNeSeBloquentPas) {
    Peak here, there;
    const TGate::dbName x("base-x");
    const auto both = [&] { here.enter(); there.enter(); std::this_thread::sleep_for(1ms); here.leave(); there.leave(); };
    const auto finished = std::async(std::launch::async, [&] {
        together(120, [&](int i) {
            if (i % 4 == 0) TGate::dataAwait(Author::tms, x, both);
            else if (i % 4 == 1) TGate::dataAwait(x, [&] { there.stay(1ms); });
            else if (i % 4 == 2) TGate::dataAwait(Author::tms, [&] { here.stay(1ms); });
            else TGate::dataAwait(x, *Author::tms.db(), both);
        });
    });
    ASSERT_EQ(finished.wait_for(30s), std::future_status::ready) << "deux blocs s'attendent l'un l'autre";
    EXPECT_EQ(here.most, 1);
    EXPECT_EQ(there.most, 1);
}

TEST_F(TGateTest, uneErreurRendLaValeurPrevueEtLibereLaBase) {
    EXPECT_EQ(TGate::dataResult(-1, Author::tms, []() -> int { throw std::runtime_error("boom"); }), -1);
    EXPECT_EQ(TGate::dataResult(Author::tms, [] { return 7; }), 7);
    EXPECT_EQ(errorIn(Author::tms, [] { throw std::runtime_error("boom"); }).message, "boom");
    EXPECT_EQ(TGate::dataResult(Author::tms, [] { return 3; }), 3);
}

TEST_F(TGateTest, desLecturesEnsembleUneEcritureSeule) {
    const TGate::dbName r("base-r");
    Gate gate(2);
    std::atomic<int> met{ 0 };
    together(2, [&](int) { TGate::dataAwait(r, RW::READ, [&] { gate.arrive(); if (gate.wait()) met++; }); });
    EXPECT_EQ(met, 2);
    std::atomic<int> readers{ 0 }, writers{ 0 }, wrong{ 0 };
    together(100, [&](int i) {
        if (i % 5 == 0) TGate::dataAwait(r, [&] { if (++writers != 1 || readers != 0) wrong++; std::this_thread::sleep_for(1ms); --writers; });
        else TGate::dataAwait(r, RW::READ, [&] { ++readers; if (writers != 0) wrong++; std::this_thread::sleep_for(1ms); --readers; });
    });
    EXPECT_EQ(wrong, 0);
}

TEST_F(TGateTest, dixEcrituresEnMemeTempsNeSePerdentPas) {
    Gate done(10);
    for (int i = 1; i <= 10; i++) TGate::data([&done, i] { author("Auteur" + std::to_string(i)).save(); done.arrive(); });
    EXPECT_TRUE(done.wait(20s));
    EXPECT_EQ(inData([] { return Author::tms.size(); }), 10);
}

/* `TApp` (ses bases, sa bande passante) et `TBand` (le partage des demandes au serveur entre applications). */
class TBandTest : public TModelerTest {
protected:
    void TearDown() override { TBand::total = before; }
    const int before = TBand::total;

    /** Le plus grand nombre de demandes de [app] à la fois, pendant qu'une demande de [other] est en cours. */
    static int peak(TApp& app, TApp& other) {
        std::promise<void> started, end;
        std::thread holder([&] { TBand::run(&other, [&] { started.set_value(); end.get_future().get(); }); });
        started.get_future().get();
        Peak p;
        together(20, [&](int) { TBand::run(&app, [&] { p.stay(10ms); }); });
        end.set_value();
        holder.join();
        return p.most;
    }
};

TEST_F(TBandTest, uneApplicationSeulePeutTousLesPrendre) {
    TBand::total = 4;
    TApp solo("solo");
    Peak p;
    together(20, [&](int) { TBand::run(&solo, [&] { p.stay(5ms); }); });
    EXPECT_EQ(p.most, 4);
}

TEST_F(TBandTest, deuxApplicationsSePartagentSelonLeurBandwidth) {
    TBand::total = 6;
    TApp go("go", 10), chat("chat", 5);
    EXPECT_EQ(peak(go, chat), 4);
    EXPECT_EQ(peak(chat, go), 2);
    chat.bandwidth(12);                                     // à chaud
    go.bandwidth(8);
    EXPECT_EQ(peak(go, chat), 2);
    EXPECT_EQ(peak(chat, go), 4);
    go.bandwidth(15);
    chat.bandwidth(5);
    EXPECT_EQ(peak(go, chat), 5);
}

TEST_F(TBandTest, uneErreurLibereSaPlace) {
    TBand::total = 1;
    TApp a("erreur");
    EXPECT_THROW(TBand::run(&a, [] { throw std::runtime_error("boom"); }), std::runtime_error);
    EXPECT_EQ(TBand::run(&a, [] { return 5; }), 5);
}

TEST_F(TBandTest, tGateAccepteUneApplicationUneBaseOuDesModeles) {
    TApp app("multi");
    Tdb& a = app.db(Tdb::Builder().dbName("tapp-a").get());
    Tdb& b = app.db(Tdb::Builder().dbName("tapp-b").get());
    EXPECT_EQ(app.dbNames(), (Textes{ "tapp-a", "tapp-b" }));
    Peak p, q;
    together(30, [&](int i) { if (i % 2) TGate::dataAwait(app, [&] { p.stay(1ms); }); else TGate::dataAwait(a, [&] { p.stay(1ms); }); });
    EXPECT_EQ(p.most, 1) << "l'application entière et l'une de ses bases : jamais en même temps";
    Gate gate(2);
    std::atomic<int> ok{ 0 };
    together(2, [&](int i) { TGate::dataAwait(i == 1 ? a : b, [&] { q.enter(); gate.arrive(); if (gate.wait()) ok++; q.leave(); }); });
    EXPECT_EQ(ok, 2);
    EXPECT_EQ(q.most, 2) << "deux de ses bases travaillent en parallèle";
}

TEST_F(TBandTest, syncEcritCeQueLesOnSyncOntEnCommun) {
    struct Config : TServerConfigBase {
        std::vector<Textes> seen;
        TServerConfigBase& with(const std::string& model, const std::string& modelHost, const std::string&, const std::any&) override { seen.push_back({ model, modelHost }); return *this; }
        TServerConfigBase& with(const std::string& link) override { seen.push_back({ link }); return *this; }
    };
    const auto config = std::make_shared<Config>();
    TApp go("GoApp", 1, "go/");
    go.sync(config, "ride", "rides/");
    go.sync(config, "rides/refresh/");
    EXPECT_EQ(config->seen, (std::vector<Textes>{ { "GoApp_ride", "go/rides/" }, { "go/rides/refresh/" } }));
    EXPECT_EQ(go.sync(nullptr, "ride", "rides/"), nullptr);
}

/* Un modèle par application (`GoMedia`, `ChatMedia`), chacun dans sa base, dérivé du même modèle commun. */
class AppModelsTest : public TModelerTest {
protected:
    static TApp& go() { static TApp app("GoApp", 10, "go/"); return app; }
    static TApp& chat() { static TApp app("ChatApp", 5, "chats/"); return app; }
    void seed() override {
        static const bool once = [] {
            const auto add = [](TApp& app, const std::string& name, const Tclass& of) { app.db(Tdb::Builder().dbDir(dossier("applis")).dbName(name).accept(of.getPackage()).get()); };
            add(go(), "go", GoMedia().clazz());
            add(chat(), "chat", ChatMedia().clazz());
            TModeler::getInstance().connect(go()).connect(chat());
            return true;
        }();
        (void)once;
        inData([] { GoMedia::tms.clear(); ChatMedia::tms.clear(); });
    }
};

TEST_F(AppModelsTest, chaqueApplicationASonModeleDansSaBase) {
    EXPECT_EQ(go().dbNames(), Textes{ GoMedia::tms.db()->dbName });
    EXPECT_EQ(chat().dbNames(), Textes{ ChatMedia::tms.db()->dbName });
    EXPECT_NE(GoMedia::tms.db(), ChatMedia::tms.db());
    inData([] { GoMedia g; g.url = "go.png"; g.save(); ChatMedia c; c.url = "chat.png"; c.save(); });
    EXPECT_EQ(inData([] { return GoMedia::tms.size(); }), 1);
    EXPECT_EQ(inData([] { return ChatMedia::tms.size(); }), 1);
    EXPECT_EQ(inData([] { return GoMedia::tms.first().url.get(); }), "go.png");
    EXPECT_EQ(inData([] { return ChatMedia::tms.first().url.get(); }), "chat.png");
}

TEST_F(AppModelsTest, uneApplicationQuiOccupeSaBaseNeBloquePasLautre) {
    Gate held(1), done(1);
    std::atomic<bool> ok{ false };
    std::thread holder([&] { TGate::dataAwait(GoMedia::tms, [&] { held.arrive(); ok = done.wait(); }); });
    ASSERT_TRUE(held.wait());
    TGate::dataAwait(ChatMedia::tms, [&] { ChatMedia c; c.url = "p.png"; c.save(); done.arrive(); });
    holder.join();
    EXPECT_TRUE(ok) << "Chat est bloqué par Go";
    Peak p;
    together(20, [&](int) { TGate::dataAwait(GoMedia::tms, [&] { p.stay(1ms); }); });
    EXPECT_EQ(p.most, 1);
}
