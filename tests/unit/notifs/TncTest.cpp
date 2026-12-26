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
#include <mutex>

#include <core/Json.h>
#include <extension/synchronization/TSyncEngine.h>
#include <notifs/Tnc.h>
#include <rtc/TMlc.h>
#include <rtc/TRtc.h>
#include "samples/Served.h"
#include "support/TestApp.h"

using namespace essais;

namespace {

/** Un moteur qui note ce que `Tnc` lui demande. */
class Engine : public TncDeepBase {
public:
    bool available() const override { return true; }
    void attach(TncHost& h) override { host = &h; attached++; }
    void start(std::int64_t id) override { did.push_back("start " + std::to_string(id)); alive = true; }
    void stop(bool push) override { did.push_back(push ? "stop push" : "stop"); alive = false; }
    void reconnect() override { did.push_back("reconnect"); }
    bool isAlive() const override { return alive; }
    void onPushToken(const std::string& token) override { host->pushTokenChanged(token); }
    TncHost* host = nullptr;
    int attached = 0;
    bool alive = false;
    Textes did;
};

/** Un appareil qui garde son journal, et ses valeurs d'un essai à l'autre. */
class Device : public TncPlatform {
public:
    struct Memory : TncStore {
        std::optional<std::string> get(const std::string& key) override { const auto it = all.find(key); return it == all.end() ? std::nullopt : std::optional<std::string>(it->second); }
        void put(const std::string& key, const std::optional<std::string>& value) override { if (value) all[key] = *value; else all.erase(key); }
        std::map<std::string, std::string> all;
    };
    TncStore& store() override { return memory; }
    std::string name() const override { return "essai"; }
    std::string appId() const override { return "essai"; }
    void log(const std::string&, const std::string& message) override { const std::lock_guard<std::mutex> g(lock); lines.push_back(message); }
    std::shared_ptr<TncSocket> openSocket(const std::string&, std::int64_t, const Headers&, std::shared_ptr<TncSocketListener>) override { return nullptr; }
    void post(const std::string&, const std::string&, const Headers&, std::function<void(int)>) override {}
    void fetchPushToken(const TncFcmConfig&, const OnToken&) override {}
    void showNotification(const TncNotice&, const TncFcmConfig&) override {}
    bool said(const std::string& what) {
        const std::lock_guard<std::mutex> g(lock);
        return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(what) != std::string::npos; });
    }
    Memory memory;

private:
    std::mutex lock;
    Textes lines;
};

std::shared_ptr<Signal> signal(const std::string& model, const std::string& items, std::int64_t id = 0) {
    const auto s = std::make_shared<Signal>();
    if (id) s->id = id;
    s->_model = model;
    s->items = Json::parse(items);
    return s;
}

} // namespace

class TncTest : public TModelerTest {
protected:
    void seed() override { Tnc::platform(device).engine(engine); }
    void TearDown() override {
        for (const auto& s : ears) s.cancel();
        Tnc::disconnect();
        Tnc::engine(nullptr).platform(nullptr);
        Tnc::config(nullptr);
    }
    /** Remet ce signal, et attend que toutes les écoutes l'aient reçu. */
    void deliver(const std::shared_ptr<Signal>& s) {
        std::atomic<bool> last{ false };
        const auto end = Tnc::listenAll([&](TncSignalGb&) { last = true; });
        engine->host->deliver(s, TncChannel::WEBSOCKET);
        EXPECT_TRUE(awaitUntil([&] { return last.load(); }));
        end.cancel();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const std::shared_ptr<Engine> engine = std::make_shared<Engine>();
    const std::shared_ptr<Device> device = std::make_shared<Device>();
    std::vector<TncSubscription> ears;
};

TEST_F(TncTest, sansMoteurRienNeSeConnecte) {
    Tnc::engine(nullptr);
    Tnc::connect(7);
    EXPECT_FALSE(Tnc::userId());
    EXPECT_TRUE(device->said("aucun moteur de notification instantanée"));
    EXPECT_EQ(Tnc::websocketState(), TncState::IDLE);
}

TEST_F(TncTest, connecterDeconnecterEtChangerDUtilisateur) {
    Tnc::connect(7);
    EXPECT_EQ(Tnc::userId(), 7);
    EXPECT_EQ(device->memory.all["user_id"], "7");
    Tnc::connect(7);                                        // le même : rien ne change
    Tnc::connect(8);
    EXPECT_EQ(engine->did, (Textes{ "start 7", "stop push", "start 8" }));
    EXPECT_EQ(engine->attached, 1);
    Tnc::reconnect();
    Tnc::disconnect();
    EXPECT_EQ(engine->did, (Textes{ "start 7", "stop push", "start 8", "reconnect", "stop push" }));
    EXPECT_FALSE(Tnc::userId());
    EXPECT_FALSE(Tnc::user().has_value());
    EXPECT_TRUE(device->memory.all.empty());
}

TEST_F(TncTest, lUtilisateurSeDonneCommeOnLAMeme) {
    Author known;
    known.id = 12;
    Tnc::connect(known);
    EXPECT_EQ(Tnc::userId(), 12);
    EXPECT_EQ(std::any_cast<Author>(Tnc::user()).id.get(), 12);
    const std::vector<std::pair<std::any, std::int64_t>> others = {
        { std::string("21"), 21 }, { std::map<std::string, std::string>{ { "id", "22" } }, 22 }, { Json{ { "id", 23 } }, 23 }, { 24, 24 },
    };
    for (const auto& [user, id] : others) { Tnc::connect(user); EXPECT_EQ(Tnc::userId(), id); }
    Tnc::connect(Author());                                 // jamais envoyé au serveur : il n'a pas d'id
    Tnc::connect(std::any(std::string("bob")));
    EXPECT_EQ(Tnc::userId(), 24);
    EXPECT_TRUE(device->said("id serveur introuvable"));
    Tnc::config([](TncConfig& c) { c.userId = [](const std::any& user) { return std::any_cast<std::string>(user).size(); }; });
    Tnc::connect(std::any(std::string("bob")));
    EXPECT_EQ(Tnc::userId(), 3);
}

TEST_F(TncTest, chaqueEcouteRecoitLesSignauxDeSesModeles) {
    Tnc::connect(7);
    std::mutex lock;
    Textes heard;
    const auto note = [&](const std::string& who) { const std::lock_guard<std::mutex> g(lock); heard.push_back(who); };
    ears.push_back(Tnc::listen({ Message::tms, Topic::tms }, [&](const TmsGb& tms, TncSignalGb& s) { note(tms.modelClass()->name() + " " + std::to_string(s.itemsOf(Message::tms).size())); }));
    ears.push_back(Tnc::listen(Topic::tms, [&](const TmsGb&, TncSignalGb&) { note("sujet"); throw std::runtime_error("boum"); }));
    ears.push_back(Tnc::listen(Topic::tms, [&](const TmsGb&, TncSignalGb&) { note("sujet aussi"); }));
    deliver(signal(Message::tms.name(), "[4, 5]"));
    EXPECT_EQ(heard, (Textes{ "Message 2" }));
    heard.clear();
    deliver(signal(Topic::tms.name(), "[]"));
    EXPECT_EQ(heard, (Textes{ "Topic 0", "sujet", "sujet aussi" }));
    EXPECT_TRUE(device->said("écouteur en erreur : boum"));
    heard.clear();
    ears[0].cancel();
    deliver(signal(Message::tms.name(), "[4]"));
    EXPECT_EQ(heard, Textes{});
}

TEST_F(TncTest, unSignalSansEcouteEstDit) {
    Tnc::connect(7);
    engine->host->deliver(signal(Message::tms.name(), "[4]", 90), TncChannel::FCM);
    EXPECT_TRUE(awaitUntil([&] { return device->said("signal 90 ignoré (aucun écouteur)"); }));
}

TEST_F(TncTest, unSignalPorteDesIdsOuLesDonnees) {
    const auto ids = signal("x", "[4, 5]"), whole = signal("x", R"([{"id": 4, "content": "salut"}])"), none = signal("x", "[]");
    EXPECT_TRUE(ids->isSignalOnly());
    EXPECT_FALSE(ids->carriesData());
    EXPECT_FALSE(whole->isSignalOnly());
    EXPECT_TRUE(whole->carriesData());
    EXPECT_FALSE(none->isSignalOnly());
    EXPECT_FALSE(none->carriesData());
    EXPECT_EQ(of(ids->itemsOf(Message::tms), [](auto& m) { return m.id.get(); }), (std::vector<std::int64_t>{ 4, 5 }));
    EXPECT_TRUE(whole->itemsOf(Message::tms).empty());
    Signal read;
    read.parse2(R"({"id": 3, "title": "Nouveau", "extraData": {"room": 8}, "inconnu": 1})");
    EXPECT_EQ(read.title.get(), "Nouveau");
    EXPECT_EQ(read.id.get(), 3);
    read.parse2("pas du JSON");
    EXPECT_EQ(read.title.get(), "Nouveau");
}

TEST_F(TncTest, lesObservateursVoientTout) {
    struct Watch : TncObserver {
        void onConnectionChanged(TncChannel c, TncState s, const std::string& detail) override { seen.push_back(name(c) + " " + name(s) + " " + detail); }
        void onNotif(TncSignalGb& n, TncChannel) override { seen.push_back("signal " + n._model.get()); }
        void onUserChanged(const std::any&, std::optional<std::int64_t> id) override { seen.push_back("utilisateur " + (id ? std::to_string(*id) : "aucun")); }
        void onPushToken(const std::string& token) override { seen.push_back("jeton " + token); throw std::runtime_error("boum"); }
        Textes seen;
    };
    const auto watch = std::make_shared<Watch>(), other = std::make_shared<Watch>();
    Tnc::config([&](TncConfig& c) { c.observer(watch); });
    const auto ear = Tnc::observe(other);
    Tnc::connect(7);
    engine->host->setState(TncChannel::WEBSOCKET, TncState::CONNECTED, "ouvert");
    EXPECT_TRUE(Tnc::isConnected());
    engine->host->setState(TncChannel::FCM, TncState::ERROR_, "");
    EXPECT_EQ(Tnc::pushState(), TncState::ERROR_);
    engine->host->deliver(signal("x", "[]"), TncChannel::FCM);
    Tnc::onPushToken("abc");
    EXPECT_EQ(Tnc::pushToken(), "abc");
    engine->host->setState(TncChannel::WEBSOCKET, TncState::DISCONNECTED, "");
    ear.cancel();
    Tnc::disconnect();
    const Textes all = { "utilisateur 7", "WEBSOCKET CONNECTED ouvert", "FCM ERROR ", "signal x", "jeton abc", "WEBSOCKET DISCONNECTED " };
    EXPECT_EQ(other->seen, all);
    Textes more = all;
    more.push_back("utilisateur aucun");
    EXPECT_EQ(watch->seen, more);
}

TEST_F(TncTest, leDernierUtilisateurRevientDeLuiMeme) {
    device->memory.all["user_id"] = "9";
    TModeler::start().notifications([](TncConfig& c) { c.host = "https://api.example.com"; c.websocket(); });
    TModeler::start().synchronization(std::make_shared<TSyncEngine>());
    EXPECT_FALSE(Tnc::userId()) << "les réglages ne le demandent pas";
    TModeler::start().notifications([](TncConfig& c) { c.autoResume = true; });
    TModeler::start().synchronization(std::make_shared<TSyncEngine>());
    EXPECT_EQ(Tnc::userId(), 9);
    EXPECT_FALSE(Tnc::user().has_value());
    EXPECT_EQ(engine->did, (Textes{ "start 9" }));
    EXPECT_EQ(engine->host->userId(), 9);
}

TEST_F(TncTest, lesAdressesSeDeduisentDeLHote) {
    TncConfig c;
    EXPECT_FALSE(c.wsUrl(7));
    EXPECT_FALSE(c.httpUrl("x"));
    c.host = " https://api.example.com/ ";
    EXPECT_EQ(c.wsUrl(7), "wss://api.example.com/ws/notifications/7/");
    EXPECT_EQ(c.httpUrl("/users/"), "https://api.example.com/users/");
    c.host = "http://localhost:8000";
    c.ws.path = "/live/{userId}";
    EXPECT_EQ(c.wsUrl(7), "ws://localhost:8000/live/7");
    c.ws.url = "wss://autre.example.com/{userId}/{userId}";
    EXPECT_EQ(c.wsUrl(7), "wss://autre.example.com/7/7");
    TncConfig d;
    d.websocket([](TncWebSocketConfig& ws) { ws.pingIntervalMs = 5; });
    d.push();
    EXPECT_TRUE(d.ws.enabled && d.fcm.enabled);
    EXPECT_EQ(d.ws.pingIntervalMs, 5);
    EXPECT_FALSE(d.fcm.web.isComplete());
    d.fcm.web.apiKey = d.fcm.web.projectId = d.fcm.web.messagingSenderId = d.fcm.web.appId = d.fcm.web.vapidKey = "x";
    EXPECT_TRUE(d.fcm.web.isComplete());
}

TEST_F(TncTest, lAppareilParDefautNAPasDeReseau) {
    const auto plain = tncPlatform();
    int code = 0;
    std::string why;
    plain->post("https://x", "{}", {}, [&](int c) { code = c; });
    plain->fetchPushToken({}, [&](const std::string&, const std::string& e) { why = e; });
    EXPECT_EQ(code, -1);
    EXPECT_FALSE(why.empty());
    EXPECT_FALSE(plain->pushAvailable());
    EXPECT_EQ(plain->openSocket("wss://x", 0, {}, nullptr), nullptr);
    plain->store().put("a", "1");
    EXPECT_EQ(plain->store().get("a"), "1");
    plain->store().put("a", std::nullopt);
    EXPECT_FALSE(plain->store().get("a"));
}

/* `TMlc` : quel texte montrer à quel lecteur. */
TEST(TMlcTest, leLecteurVoitSaLangueOuLOriginal) {
    const std::string vo = "Bonjour", i18n = R"({"en": "Hello", "es": " ", "_lang": "fr"})";
    EXPECT_EQ(TMlc::text(vo, i18n, "en"), "Hello");
    EXPECT_EQ(TMlc::text(vo, i18n, "en-US"), "Hello");
    EXPECT_EQ(TMlc::text(vo, i18n, "it"), "Hello") << "langue non servie : l'anglais";
    EXPECT_EQ(TMlc::text(vo, i18n, "fr"), vo);
    EXPECT_EQ(TMlc::text(vo, i18n, "es"), vo) << "traduction vide";
    EXPECT_EQ(TMlc::text(vo, i18n, "de"), vo) << "pas encore traduit";
    EXPECT_EQ(TMlc::text(vo, i18n, "en", true), vo);
    EXPECT_EQ(TMlc::text(vo, "", "en"), vo);
    EXPECT_EQ(TMlc::text(vo, "illisible", "en"), vo);
    EXPECT_TRUE(TMlc::translated(vo, i18n, "en"));
    EXPECT_FALSE(TMlc::translated(vo, i18n, "fr"));
    EXPECT_FALSE(TMlc::translated(vo, i18n, "en", true));
    EXPECT_EQ(TMlc::langOfText(i18n), "fr");
    EXPECT_EQ(TMlc::langOfText("{}"), "");
    EXPECT_EQ(TMlc::langOf(" PT "), "pt");
    EXPECT_EQ(TMlc::langOf(""), "en");
}

/* `TRtc` : les lives, par le moteur de la synchronisation. */
class TRtcTest : public TModelerTest {};

TEST_F(TRtcTest, sansMoteurChaqueDemandeLeDit) {
    EXPECT_FALSE(TRtc::available());
    TRtcReply got;
    TRtc::join("abc", "Alice", [&](const TRtcReply& r) { got = r; });
    EXPECT_FALSE(got.ok);
    EXPECT_EQ(got.error, "pas disponible dans cette version");
}

TEST_F(TRtcTest, leMoteurRecoitLesDemandesEtPrevient) {
    struct Deep : TRtcDeepBase {
        bool available() const override { return true; }
        void attach(TRtcHost& h) override { host = &h; }
        void call(const std::string& action, const std::map<std::string, std::string>& args, const std::function<void(const TRtcReply&)>& reply) override { reply({ true, action + " " + args.at("code") + " " + host->config().app, "" }); }
        TRtcHost* host = nullptr;
    };
    auto& engine = TModeler::start().syncEngine();
    const auto usual = engine.rtcDeep;
    const auto deep = std::make_shared<Deep>();
    engine.rtcDeep = deep;
    TRtc::config([](TRtcConfig& c) { c.app = "ShopApp"; });
    TRtcReply got;
    TRtc::end("abc", [&](const TRtcReply& r) { got = r; });
    EXPECT_TRUE(got.ok);
    EXPECT_EQ(got.json, "end abc ShopApp");
    int heard = 0;
    auto ear = TRtc::listen([&](const TRtcEvent&) { heard++; });
    deep->host->deliver({});
    ear.cancel();
    deep->host->deliver({});
    EXPECT_EQ(heard, 1);
    engine.rtcDeep = usual;
}
