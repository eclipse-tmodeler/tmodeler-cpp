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
#include <future>
#include <mutex>
#include <set>

#include <core/Json.h>
#include <extension/synchronization/TSyncEngine.h>
#include <feature/TBand.h>
#include <feature/TFeature.h>
#include "samples/Served.h"
#include "support/TestApp.h"

using namespace essais;

namespace {

/** Une demande arrivée au serveur, et de quoi y répondre. */
struct Asked {
    std::string how;
    KeysType keys;
    ResultCallback answer;
    std::shared_ptr<RequestConfigBase> config;
    TFeatureGb& feature() const { return *config->feature; }
    std::map<std::string, std::string> params() const { std::map<std::string, std::string> p; feature().getParams(p); return p; }
    /** Le serveur rend ces objets du modèle principal. */
    void give(const KeysType& ids) const {
        if (config->flow) {                                 // une liste demandée par une fonctionnalité n'a pas de flux
            config->flow->availableCount(static_cast<int>(ids.size()));
            config->flow->only(ids);
        }
        answer(ids);
    }
};

/** Un faux serveur : il reçoit les demandes de `Message`, et répond ce que dit l'essai. */
struct Server {
    std::mutex lock;
    std::vector<Asked> asked;
    std::function<void(const Asked&)> answers;
    void take(Asked one) {
        std::function<void(const Asked&)> f;
        { const std::lock_guard<std::mutex> g(lock); asked.push_back(one); f = answers; }
        if (f) f(one);
    }
    std::size_t count() { const std::lock_guard<std::mutex> g(lock); return asked.size(); }
    Asked at(std::size_t i) { const std::lock_guard<std::mutex> g(lock); return asked.at(i); }
    static std::shared_ptr<Server>& now() { static std::shared_ptr<Server> one; return one; }
};

Message message(const std::string& content) { Message m; m.content = content; return m; }

/** Envoie un message, avec les réglages d'un niveau d'optimisation. */
class SendMessage : public TFeature<Message> {
public:
    SendMessage() = default;
    explicit SendMessage(const Message& m, Optimization level = Optimization::NONE) : _level(level) { inject(m); }
    Optimization optimization() const override { return _level; }
    std::vector<TmsGb> modelsLinked() const override { return { Topic::tms }; }
    std::shared_ptr<TServerConfigBase> onSync() const override { return std::make_shared<Address>("messages/create/"); }
    using TFeature::inject;
    bool flash() const { return isFlashMode(); }
    void slow() { flashMode = false; }

private:
    Optimization _level = Optimization::NONE;
};

} // namespace

class TFeatureTest : public TModelerTest {
protected:
    void seed() override {
        static const bool heard = [] {
            const auto hear = [](const char* how) {
                return [how](KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config) { if (const auto s = Server::now()) s->take({ how, ids, res, config }); };
            };
            Message::tms.onServeCreate(hear("create"));
            Message::tms.onServeRefresh(hear("refresh"));
            return true;
        }();
        (void) heard;
        inData([] { Message::tms.clear(); Topic::tms.clear(); });
        Server::now() = server;
    }
    void TearDown() override { Server::now() = nullptr; TBand::total = before; }
    /** Enregistre ce que le serveur rend, comme le fait la synchronisation. */
    static KeysType stored(const std::string& content) { return inData([&] { Message m = message(content); m.id = 70; Message::tms.save(true, m); return KeysType{ m._id.get() }; }); }
    template <class F>
    static Textes loaded(F& flow) {
        EXPECT_TRUE(awaitUntil([&] { return !flow.isLoading.value(); }));       // la page est donnée juste avant que le flux soit libre
        std::promise<Textes> got;
        flow.load([&](const auto& page) { got.set_value(of(page, [](auto& m) { return m.content.get(); })); });
        return got.get_future().get();
    }
    const std::shared_ptr<Server> server = std::make_shared<Server>();
    const int before = TBand::total;
};

TEST_F(TFeatureTest, pushEnvoieCeQuEllePorteEtRendUnFluxDesObjetsDuServeur) {
    bool forced = false;
    server->answers = [&](const Asked& a) { forced = a.feature().forcePush; a.give(stored("bonjour")); };
    std::promise<TFlow<Message>> got;
    std::mutex lock;
    std::vector<int> seen;
    const auto f = std::make_shared<SendMessage>(message("bonjour"));
    f->observer([&](const FeatureEvent& e) { const std::lock_guard<std::mutex> g(lock); seen.push_back(e.progress); });
    f->push([&](TFlow<Message>* flow) { ASSERT_NE(flow, nullptr); got.set_value(*flow); });
    TFlow<Message> flow = got.get_future().get();
    EXPECT_EQ(flow.availableCount(), 1);
    EXPECT_EQ(flow.bufferSize(), 25);
    EXPECT_EQ(loaded(flow), (Textes{ "bonjour" }));
    const Asked a = server->at(0);
    EXPECT_EQ(a.how, "refresh");
    EXPECT_FALSE(a.config->pull);
    EXPECT_TRUE(forced);
    EXPECT_FALSE(f->forcePush);
    EXPECT_EQ(&a.feature(), f.get());
    Message sent;
    sent.parse(a.params().at("t_meta"));
    EXPECT_EQ(sent.content.get(), "bonjour");
    EXPECT_TRUE(awaitUntil([&] { const std::lock_guard<std::mutex> g(lock); return seen.size() >= 2; }));
    EXPECT_EQ(seen, (std::vector<int>{ 0, 5 }));
}

TEST_F(TFeatureTest, lesObjetsDonnesAPushPartentAvecElle) {
    server->answers = [](const Asked& a) { a.give({}); };
    std::promise<int> got;
    const auto f = std::make_shared<SendMessage>();
    f->push({ message("un"), message("deux") }, [&](TFlow<Message>* flow) { got.set_value(flow ? flow->availableCount() : -1); });
    EXPECT_EQ(got.get_future().get(), 0);
    EXPECT_EQ(server->at(0).how, "refresh");
    EXPECT_EQ(of(f->getItems(Message::tms), [](auto& m) { return static_cast<Message&>(*m).content.get(); }), (Textes{ "un", "deux" }));
    EXPECT_EQ(of(f->items, [](auto& m) { return m.content.get(); }), (Textes{ "un", "deux" }));
}

TEST_F(TFeatureTest, sansFlashModeLesObjetsPartentCommeDesCreations) {
    server->answers = [](const Asked& a) { a.give(a.keys); };
    const Message m = inData([] { Message one = message("lent"); one.save(); return one; });
    std::promise<Textes> got;
    const auto f = std::make_shared<SendMessage>();
    f->slow();
    f->push({ m }, [&](TFlow<Message>* flow) { got.set_value(flow ? loaded(*flow) : Textes{ "rien" }); });
    EXPECT_EQ(got.get_future().get(), (Textes{ "lent" }));
    EXPECT_EQ(server->at(0).how, "create");
    EXPECT_EQ(server->at(0).keys, (KeysType{ m._id.get() }));
}

TEST_F(TFeatureTest, pullEtBuildDisentAuServeurCeQuIlFaut) {
    server->answers = [](const Asked& a) { a.give({}); };
    const auto f = std::make_shared<SendMessage>();
    std::promise<bool> one, two;
    f->pull([&](TFlow<Message>* flow) { one.set_value(flow != nullptr); });
    EXPECT_TRUE(one.get_future().get());
    EXPECT_TRUE(server->at(0).config->pull);
    Message m;
    f->build(Message::tms.with(m).lazy().filter(m.read == false).order(-m._id), [&](TFlow<Message>* flow) { two.set_value(flow != nullptr); });
    EXPECT_TRUE(two.get_future().get());
    const auto config = server->at(1).config;
    EXPECT_FALSE(config->pull);
    ASSERT_TRUE(config->cmd);
    EXPECT_NE(config->cmd->find("App_message"), std::string::npos) << *config->cmd;
    EXPECT_NE(config->cmd->find("read"), std::string::npos) << *config->cmd;
}

TEST_F(TFeatureTest, uneRequeteSurUnAutreModelePartAvecElle) {
    server->answers = [](const Asked& a) { a.give({}); };
    const auto f = std::make_shared<SendMessage>();
    f->inject(Topic::tms, [](auto& tms, auto& t) { return tms.filter(t.name == "sport"); });
    f->inject("count", 3);
    f->inject("draft", false);
    f->inject("title", std::string("été"));
    std::promise<void> got;
    f->push([&](TFlow<Message>*) { got.set_value(); });
    got.get_future().get();
    auto params = server->at(0).params();
    EXPECT_EQ(params["count"], "3");
    EXPECT_EQ(params["draft"], "false");
    EXPECT_EQ(params["title"], "été");
    EXPECT_NE(params["t_cmd_App_topic"].find("sport"), std::string::npos);
    EXPECT_NE(params["t_cmd_App_topic"].find("App_topic"), std::string::npos);
}

TEST_F(TFeatureTest, chaqueNiveauDOptimisationApporteSesReglages) {
    const auto at = [](Optimization level) { return std::make_shared<SendMessage>(Message(), level); };
    const auto none = at(Optimization::NONE), low = at(Optimization::LOW), medium = at(Optimization::MEDIUM), high = at(Optimization::HIGH);
    EXPECT_EQ((std::vector<int>{ none->depth(), low->depth(), medium->depth(), high->depth() }), (std::vector<int>{ 3, 3, 1, 0 }));
    EXPECT_EQ(wire(none->responseMode()), "file");
    EXPECT_EQ(wire(low->responseMode()), "file");
    EXPECT_EQ(wire(medium->responseMode()), "text");
    EXPECT_EQ(wire(high->responseMode()), "text");
    none->slow();
    high->slow();
    EXPECT_FALSE(none->flash());
    EXPECT_TRUE(high->flash()) << "le niveau passe avant le réglage de la classe";
    server->answers = [](const Asked& a) { a.give({}); };
    for (const auto& f : { none, high }) {
        std::promise<bool> links;
        f->push([&](TFlow<Message>* flow) { links.set_value(flow->isDeepLinkResolve()); });
        EXPECT_EQ(links.get_future().get(), f == none);
    }
}

TEST_F(TFeatureTest, uneListeDemandeeDansUnFluxOuParUneFonctionnalite) {
    const KeysType keys = stored("bonjour");
    server->answers = [keys](const Asked& a) { a.give(keys); };
    TFlow<Message> flow(Message::tms, TFlow<Message>::Mode::MANUAL, 10);
    const auto f = std::make_shared<SendMessage>();
    const auto demande = [&](Tlist<Message> all) {
        std::promise<bool> done;
        const std::size_t before = server->count();
        all.build([&](const Tlist<Message>* r) { done.set_value(r != nullptr); });
        EXPECT_TRUE(done.get_future().get());
        EXPECT_EQ(server->count(), before + 1);
        return server->at(before);
    };
    for (const Tlist<Message>& all : { Message::tms.asFlow(flow), Message::tms.collectAsFlow(flow), Message::tms.all().asFlow(flow) }) EXPECT_EQ(demande(all).config->flow, flow.gb());
    for (const Tlist<Message>& all : { Message::tms.asFeature(f), Message::tms.executeAsFeature(f), Message::tms.all().executeAsFeature(f) }) EXPECT_EQ(&demande(all).feature(), f.get());
    const auto rendu = [&](const auto& demander) {
        std::promise<TFlow<Message>> got;
        demander([&](TFlow<Message>* r) { ASSERT_NE(r, nullptr); got.set_value(*r); });
        TFlow<Message> filled = got.get_future().get();
        return loaded(filled);
    };
    EXPECT_EQ(rendu([&](auto r) { Message::tms.all().buildAsFlow(flow, r); }), (Textes{ "bonjour" }));
    // `serve` n'envoie que ce que le serveur n'a pas encore : rien quand tout y est, comme en Kotlin.
    const std::size_t before = server->count();
    rendu([&](auto r) { Message::tms.all().serveAsFlow(flow, r); });
    EXPECT_EQ(server->count(), before);
    const Tlist<Message> neufs = inData([] { Message m = message("à envoyer"); Message::tms.save(m); return Tlist<Message>({ m }); });
    const std::size_t sent = server->count();
    flow.restart();
    EXPECT_EQ(rendu([&](auto r) { neufs.serveAsFlow(flow, r); }), (Textes{ "bonjour" }));
    ASSERT_EQ(server->count(), sent + 1);
    EXPECT_EQ(server->at(sent).how, "create");
    EXPECT_EQ(server->at(sent).config->flow, flow.gb());
}

TEST_F(TFeatureTest, flowDonneCeQueLeServeurARenduDUnAutreModele) {
    const KeysType keys = inData([] { Topic a, b, c; a.name = "sport"; b.name = "santé"; c.name = "météo"; Topic::tms.save(a, b, c); return KeysType{ a._id.get(), c._id.get() }; });
    const auto f = std::make_shared<SendMessage>();
    const auto names = [](TFlow<Topic> flow) {
        EXPECT_TRUE(awaitUntil([&] { return !flow.isLoading.value(); }));
        flow.restart();
        std::promise<Textes> got;
        flow.load([&](const Tlist<Topic>& page) { got.set_value(of(page, [](auto& t) { return t.name.get(); })); });
        return got.get_future().get();
    };
    f->received(Topic::tms, keys);
    EXPECT_EQ(f->flow(Topic::tms).availableCount(), 2);
    EXPECT_EQ(names(f->flow(Topic::tms)), (Textes{ "sport", "météo" }));
    f->received(Topic::tms, {});                            // la réponse suivante n'en rend aucun
    EXPECT_EQ(f->flow(Topic::tms).availableCount(), 0);
    EXPECT_EQ(names(f->flow(Topic::tms)), Textes{});
}

TEST_F(TFeatureTest, uneDemandeAttendQueLaPrecedenteAitRendueSaPlace) {
    TBand::total = 1;
    std::atomic<int> done{ 0 };
    for (int i = 0; i < 3; i++) std::make_shared<SendMessage>(message("m"))->push([&](TFlow<Message>*) { done++; });
    for (std::size_t i = 0; i < 3; i++) {
        ASSERT_TRUE(awaitUntil([&] { return server->count() == i + 1; }));
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        EXPECT_EQ(server->count(), i + 1) << "une seule à la fois";
        server->at(i).give({});
    }
    EXPECT_TRUE(awaitUntil([&] { return done == 3; }));
}

TEST_F(TFeatureTest, desDemandesQuiAttendentNOccupentAucunFil) {
    TBand::total = 1;
    std::atomic<int> done{ 0 };
    for (int i = 0; i < 200; i++) std::make_shared<SendMessage>()->push([&](TFlow<Message>*) { done++; });
    ASSERT_TRUE(awaitUntil([&] { return server->count() == 1; }));
    EXPECT_TRUE(inData([] { return Author::tms.isEmpty(); })) << "les données restent accessibles";
    std::promise<void> free;
    TGate::back([&] { free.set_value(); });
    EXPECT_EQ(free.get_future().wait_for(std::chrono::seconds(2)), std::future_status::ready);
    server->answers = [](const Asked& a) { a.give({}); };
    server->at(0).give({});
    EXPECT_TRUE(awaitUntil([&] { return done == 200; }));
}

TEST_F(TFeatureTest, uneErreurRendLaMainEtLaPlace) {
    TBand::total = 1;
    struct Broken : TFeature<Message> { std::vector<TmsGb> modelsMain() const override { return {}; } };
    std::promise<bool> got;
    std::make_shared<Broken>()->push([&](TFlow<Message>* flow) { got.set_value(flow != nullptr); });
    EXPECT_FALSE(got.get_future().get());
    server->answers = [](const Asked& a) { a.give({}); };
    std::promise<bool> next;
    std::make_shared<SendMessage>()->push([&](TFlow<Message>* flow) { next.set_value(flow != nullptr); });
    EXPECT_TRUE(next.get_future().get());
}

TEST_F(TFeatureTest, elleSeCreeAvecMakeShared) {
    SendMessage local;
    try { local.push([](TFlow<Message>*) {}); FAIL() << "elle doit le refuser"; }
    catch (const std::logic_error& e) { EXPECT_NE(std::string(e.what()).find("std::make_shared"), std::string::npos) << e.what(); }
}

TEST_F(TFeatureTest, leMoteurEcritLaDemandeEtLitLesSignaux) {
    struct Deep : TFeatureDeepBase {
        std::string data(TFeatureGb& f, const std::vector<TBaseModel*>& main) override { return std::to_string(f.models().size()) + " modèles, " + std::to_string(main.size()) + " objets"; }
        void handleNotification(TFeatureGb&, TBaseModel& notif, const std::function<void(bool)>& result) override { result(static_cast<Signal&>(notif).isSignalOnly()); }
    };
    const auto f = std::make_shared<SendMessage>();
    EXPECT_EQ(f->data({}), "") << "sans moteur, rien ne part";
    auto& engine = TModeler::start().syncEngine();
    const auto usual = engine.featureDeep;
    engine.featureDeep = std::make_shared<Deep>();
    Message m;
    EXPECT_EQ(f->data({ &m }), "2 modèles, 1 objets");
    std::vector<bool> pulls;
    Signal ids, whole;
    ids.items = Json::parse("[4, 5]");
    whole.items = Json::parse(R"([{"id": 4}])");
    for (Signal* s : { &ids, &whole }) f->handleNotification(*s, [&](bool pull) { pulls.push_back(pull); });
    EXPECT_EQ(pulls, (std::vector<bool>{ true, false }));
    engine.featureDeep = usual;
}

TEST_F(TFeatureTest, laLectureDUneReponseAvanceSansJamaisReculer) {
    std::mutex lock;
    std::vector<int> seen;
    const auto f = std::make_shared<SendMessage>();
    f->observer([&](const FeatureEvent& e) { const std::lock_guard<std::mutex> g(lock); EXPECT_EQ(e.stage, Stage::PARSING); seen.push_back(e.progress); });
    std::vector<Message> all(4, message("un message assez long"));
    f->parsing(std::string(all[0].data().size() * 4, ' '));
    for (Message& m : all) f->update({ &m });
    f->update({ &all[0] });                                 // plus lu qu'annoncé : 100 % au plus
    ASSERT_TRUE(awaitUntil([&] { const std::lock_guard<std::mutex> g(lock); return seen.size() == 6; }));
    const std::lock_guard<std::mutex> g(lock);
    std::sort(seen.begin(), seen.end());
    EXPECT_EQ(seen.front(), 80);
    EXPECT_EQ(seen.back(), 99);
}

TEST_F(TFeatureTest, lesEtapesSeSuiventSansTrou) {
    const std::vector<Stage> all = { Stage::FS_RECEIVED, Stage::FS_STARTED, Stage::TSM_SCHEDULED, Stage::TSM_STARTED, Stage::META_PREPARING, Stage::META_LOADING,
        Stage::REQUESTING, Stage::RESPONSE_READY, Stage::STREAMING, Stage::PARSING };
    for (std::size_t i = 1; i < all.size(); i++) EXPECT_EQ(range(all[i]).first, range(all[i - 1]).second);
    EXPECT_EQ(computeProgress(Stage::STREAMING, std::nullopt), 65);
    EXPECT_EQ(computeProgress(Stage::STREAMING, 50), 72);
    EXPECT_EQ(computeProgress(Stage::COMPLETED, std::nullopt), 100);
    EXPECT_EQ(computeProgress(Stage::FAILED, 10), 100);
}
