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
#include <thread>

#include <core/Json.h>
#include <extension/intelligence/TAiEngine.h>
#include <intelligence/agent/TAgent.h>
#include <intelligence/assistant/TAssistant.h>
#include <intelligence/learn/TClassifier.h>
#include <intelligence/learn/TDeepNet.h>
#include <intelligence/learn/TLearner.h>
#include <intelligence/learn/TNeuralNet.h>
#include <intelligence/learn/TNeuron.h>
#include <intelligence/learn/TRecommender.h>
#include <intelligence/tools/TAiTools.h>
#include "support/TestApp.h"

using namespace essais;

namespace {

const std::string ABSENT = "pas disponible dans cette version";

/** Attend la réponse d'un appel qui la donne à une fonction. */
template <class R, class F>
R answer(F&& ask) {
    std::promise<R> got;
    ask([&](const R& r) { got.set_value(r); });
    return got.get_future().get();
}

/** Un modèle de langage qui fait ce que dit l'essai. */
struct Mind : TAgentDeepBase {
    using Work = std::function<void(TAgentHost& host, const std::function<void(const TAgentReply&)>& reply)>;
    explicit Mind(Work w = nullptr) : work(std::move(w)) {}
    bool available() const override { return true; }
    void attach(TAgentHost& h) override { host = &h; }
    void ask(const std::string& text, const std::vector<TAgentTurn>& turns, const std::optional<std::string>& who, const std::function<void(const TAgentReply&)>& reply) override {
        instruction = text;
        history = turns;
        persona = who;
        work(*host, reply);
    }
    TAgentHost* host = nullptr;
    Work work;
    std::string instruction;
    std::vector<TAgentTurn> history;
    std::optional<std::string> persona;
};

} // namespace

class TAgentTest : public TModelerTest {
protected:
    void TearDown() override { TAgent::getInstance().engine(nullptr); TAgent::config(nullptr); }
    /** Le modèle demande ces commandes l'une après l'autre ; rend ce que chacune a répondu. */
    static Textes run(const std::vector<TAgentCall>& calls, TAgentReply* told = nullptr) {
        Textes got;
        TAgent::getInstance().engine(std::make_shared<Mind>([&](TAgentHost& host, const std::function<void(const TAgentReply&)>& reply) {
            for (const TAgentCall& c : calls) {
                const TAgentResult r = answer<TAgentResult>([&](const TAgentDone& done) { host.call(c, done); });
                got.push_back((r.ok() ? "oui " : "non ") + r.text.value_or(""));
            }
            reply({ "fini", {}, std::nullopt, "essai" });
        }));
        const TAgentReply r = answer<TAgentReply>([](const TAgent::Reply& reply) { TAgent::ask("fais-le", reply); });
        if (told) *told = r;
        return got;
    }
    static Textes statuses(const std::vector<TAgentLog>& all) { return of(all, [](auto& l) { return l.command + " " + name(l.status); }); }
};

TEST_F(TAgentTest, sansMoteurIlLeDit) {
    EXPECT_FALSE(TAgent::getInstance().available());
    const TAgentReply r = answer<TAgentReply>([](const TAgent::Reply& reply) { TAgent::ask("bonjour", reply); });
    EXPECT_FALSE(r.text);
    EXPECT_EQ(r.error, ABSENT);
}

TEST_F(TAgentTest, seulesLesCommandesDeLaListeSontLancees) {
    std::vector<TAgentLog> kept;
    TAgent::config([&](TAgentConfig& c) {
        c.command("hello", "Dire bonjour", [](TAgentCommandBuilder& it) {
            it.param("name", "À qui");
            it.run([](const TAgentArgs& args, const TAgentDone& done) { done(TAgentResult::ok("bonjour " + args.string("name", "toi"))); });
        });
        c.command("broken", "Se casse", [](TAgentCommandBuilder& it) { it.run([](const TAgentArgs&, const TAgentDone&) { throw std::runtime_error("boum"); }); });
        c.command("empty", "Sans action", nullptr);
        c.journal([&](const TAgentLog& l) { kept.push_back(l); throw std::runtime_error("journal cassé"); });
    });
    TAgentReply told;
    EXPECT_EQ(run({ { "hello", { { { "name", "Alice" } } } }, { "rm", {} }, { "broken", {} }, { "empty", {} } }, &told),
        (Textes{ "oui bonjour Alice", "non commande inconnue : rm", "non boum", "non commande empty sans action" }));
    EXPECT_EQ(told.text, "fini");
    EXPECT_EQ(told.model, "essai");
    const Textes all = { "hello DONE", "rm UNKNOWN_COMMAND", "broken FAILED", "empty FAILED" };
    EXPECT_EQ(statuses(told.calls), all);
    EXPECT_EQ(statuses(kept), all);
    EXPECT_EQ(kept[0].instruction, "fais-le");
    EXPECT_EQ(kept[0].args.at("name"), "Alice");
    EXPECT_GT(kept[0].time, 1'700'000'000'000);
}

TEST_F(TAgentTest, uneCommandeQuiEcritDemandeLAccord) {
    int written = 0;
    const auto rules = [&](TAgentConfig& c) { c.command("write", "Écrire", true, [&](TAgentCommandBuilder& it) { it.run([&](const TAgentArgs&, const TAgentDone& done) { written++; done(TAgentResult::ok("écrit")); }); }); };
    TAgentReply told;
    TAgent::config(rules);
    EXPECT_EQ(run({ { "write", {} } }, &told), (Textes{ "non commande write refusée : confirmation requise" }));
    EXPECT_EQ(statuses(told.calls), (Textes{ "write REFUSED" }));
    for (const bool yes : { false, true }) {
        TAgent::config([&](TAgentConfig& c) { rules(c); c.confirm([yes](const TAgentCall& call, const std::function<void(bool)>& says) { EXPECT_EQ(call.command, "write"); says(yes); }); });
        EXPECT_EQ(run({ { "write", {} } }), (Textes{ yes ? "oui écrit" : "non commande write refusée par l'utilisateur" }));
        EXPECT_EQ(written, yes ? 1 : 0);
    }
}

TEST_F(TAgentTest, uneInstructionNeLancePasTropDeCommandes) {
    TAgent::config([](TAgentConfig& c) { c.maxSteps = 2; c.command("a", "", [](TAgentCommandBuilder& it) { it.run([](const TAgentArgs&, const TAgentDone& done) { done(TAgentResult::ok("fait")); }); }); });
    EXPECT_EQ(run({ { "a", {} }, { "a", {} }, { "a", {} } }), (Textes{ "oui fait", "oui fait", "non trop de commandes pour une instruction" }));
    EXPECT_EQ(run({ { "a", {} } }), (Textes{ "oui fait" })) << "le compte repart à chaque instruction";
}

TEST_F(TAgentTest, ilLitLesModelesDonnes) {
    inData(seedAuthors);
    TAgent::config([](TAgentConfig& c) { c.models(Author::tms, Author::tms, "rien_de_tel"); });
    ASSERT_EQ(TAgent::getInstance().commands().size(), 1u);
    const std::string read = TAgent::getInstance().commands()[0].name;
    EXPECT_EQ(read.rfind("read_", 0), 0u);
    EXPECT_NE(read.find("author"), std::string::npos);
    const Textes got = run({ { read, {} }, { read, { { { "field", "name" }, { "value", "ALICE" } } } }, { read, { { { "field", "age" }, { "value", "30" } } } }, { read, { { { "field", "rien" }, { "value", "x" } } } } });
    const auto names = [](const std::string& text) { Textes r; for (const Json& row : Json::parse(text.substr(text.find('[')))) r.push_back(row["name"]); return r; };
    EXPECT_EQ(names(got[0]).size(), 6u);
    EXPECT_EQ(names(got[1]), (Textes{ "Alice" }));
    EXPECT_EQ(names(got[2]), (Textes{ "Alice", "Frank" }));
    EXPECT_EQ(got[3], "oui []");
}

TEST_F(TAgentTest, uneLongueListeEstCoupee) {
    inData([] { Tlist<Author> all; for (int i = 0; i < 23; i++) all.push_back(author("Élise " + std::to_string(i), 30)); Author::tms.save(all); });
    TAgent::config([](TAgentConfig& c) { c.models(Author::tms); });
    const std::string read = TAgent::getInstance().commands()[0].name;
    const Textes got = run({ { read, { { { "field", "age" }, { "value", "30" } } } }, { read, { { { "field", "name" }, { "value", "éLISE 7" } } } } });
    EXPECT_NE(got[0].find(" (23 lignes, 20 montrées)"), std::string::npos) << got[0];
    EXPECT_NE(got[1].find("\"name\":\"Élise 7\""), std::string::npos) << got[1];
}

TEST_F(TAgentTest, sesQuestionsOntDesReponsesFermees) {
    std::vector<TAgentChoice> asked;
    Textes says = { "rouge" };
    TAgent::config([&](TAgentConfig& c) { c.choose([&](const TAgentChoice& choice, const std::function<void(const Textes&)>& reply) { asked.push_back(choice); reply(says); }); });
    const TAgentCall ask{ "ask_choice", { { { "question", "Quelle couleur ?" }, { "options", " rouge | bleu ||" }, { "multiple", "Oui" } } } };
    EXPECT_EQ(run({ ask, { "ask_choice", {} } }), (Textes{ "oui réponse de l'utilisateur : rouge", "non aucune réponse proposée" }));
    ASSERT_EQ(asked.size(), 1u);
    EXPECT_EQ(asked[0].options, (Textes{ "rouge", "bleu" }));
    EXPECT_TRUE(asked[0].multiple);
    says.clear();
    EXPECT_EQ(run({ ask }), (Textes{ "non l'utilisateur n'a pas répondu" }));
}

TEST_F(TAgentTest, lesOperationsDeLApplicationDeviennentDesCommandes) {
    struct Source : TAgentOperations {
        int reads = 0;
        bool broken = false;
        void catalog(const std::function<void(const std::vector<TAgentOperation>&)>& done) override {
            reads++;
            if (broken) throw std::runtime_error("illisible");
            done({ { "list_tasks", "Lister", {}, false, { { "path", "/tasks/" } } } });
        }
        void run(const TAgentOperation& op, const TAgentArgs&, const TAgentDone& done) override { done(TAgentResult::ok(op.data.at("path"))); }
    };
    const auto source = std::make_shared<Source>();
    TAgent::config([&](TAgentConfig& c) { c.operations(source); });
    for (int i = 0; i < 2; i++) EXPECT_EQ(run({ { "list_tasks", {} } }), (Textes{ "oui /tasks/" }));
    EXPECT_EQ(source->reads, 1) << "le catalogue est lu une fois par réglage";
    source->broken = true;
    TAgent::config([&](TAgentConfig& c) { c.operations(source); });
    EXPECT_EQ(run({ { "list_tasks", {} } }), (Textes{ "non commande inconnue : list_tasks" }));
}

TEST_F(TAgentTest, uneErreurDuModeleArriveDansLaReponse) {
    TAgent::getInstance().engine(std::make_shared<Mind>([](TAgentHost&, const std::function<void(const TAgentReply&)>&) { throw std::runtime_error("plus de mémoire"); }));
    const TAgentReply r = answer<TAgentReply>([](const TAgent::Reply& reply) { TAgent::ask("x", reply); });
    EXPECT_EQ(r.error, "plus de mémoire");
}

TEST_F(TAgentTest, lesArgumentsSeLisentSansErreur) {
    const TAgentArgs args({ { "n", "12" }, { "m", "12 kg" } });
    EXPECT_EQ(args.number("n"), 12);
    EXPECT_FALSE(args.number("m"));
    EXPECT_FALSE(args.number("rien"));
    EXPECT_EQ(args["n"], "12");
    EXPECT_FALSE(args["rien"]);
    EXPECT_EQ(args.string("rien", "défaut"), "défaut");
}

/* `TAssistant` : un personnage, sa conversation, sa voix. */
class TAssistantTest : public TModelerTest {
protected:
    struct Lady : TAssistantDeepBase {
        bool available() const override { return true; }
        std::string name() const override { return "Ada"; }
        void attach(TAssistantHost& h) override { host = &h; }
        void say(const std::string& text, const std::vector<TAgentTurn>& turns, const Reply& reply) override {
            seen = turns;
            if (text == "erreur") return reply({ std::nullopt, std::nullopt, {}, "panne", std::nullopt });
            reply({ "tu as dit : " + text, std::nullopt, {}, std::nullopt, host->config().language });
        }
        void talk(const TFile& audio, const std::vector<TAgentTurn>&, const Reply& reply) override { reply({ "bien reçu", "voix de " + audio.name(), {}, std::nullopt, std::nullopt }); }
        TAssistantHost* host = nullptr;
        std::vector<TAgentTurn> seen;
    };
    void TearDown() override { TAssistant::clear(); TAssistant::config(nullptr); TAssistant::getInstance().engine(nullptr); }
    static TAssistantReply say(const std::string& text) { return answer<TAssistantReply>([&](const TAssistant::Reply& reply) { TAssistant::say(text, reply); }); }
    static Textes turns(const std::vector<TAgentTurn>& all) { return of(all, [](auto& t) { return t.role + " " + t.text; }); }
};

TEST_F(TAssistantTest, sansMoteurIlLeDit) {
    EXPECT_FALSE(TAssistant::getInstance().available());
    EXPECT_EQ(TAssistant::name(), "");
    EXPECT_EQ(say("bonjour").error, ABSENT);
    EXPECT_EQ(answer<TAssistantReply>([](const TAssistant::Reply& reply) { TAssistant::talk(TFile("a.wav"), reply); }).error, ABSENT);
}

TEST_F(TAssistantTest, ilGardeLaConversation) {
    const auto lady = std::make_shared<Lady>();
    TAssistant::getInstance().engine(lady);
    TAssistant::config([](TAssistantConfig& c) { c.maxHistory = 2; c.language = "en"; });
    EXPECT_EQ(TAssistant::name(), "Ada");
    EXPECT_EQ(say("un").text, "tu as dit : un");
    EXPECT_EQ(say("deux").model, "en");
    EXPECT_EQ(say("erreur").error, "panne");
    const TAssistantReply spoken = answer<TAssistantReply>([](const TAssistant::Reply& reply) { TAssistant::talk(TFile("a.wav"), reply); });
    EXPECT_EQ(spoken.heard, "voix de a.wav");
    EXPECT_EQ(turns(TAssistant::getInstance().history()), (Textes{ "user un", "assistant tu as dit : un", "user deux", "assistant tu as dit : deux", "user voix de a.wav", "assistant bien reçu" }));
    say("trois");
    EXPECT_EQ(turns(lady->seen), (Textes{ "user voix de a.wav", "assistant bien reçu" })) << "les deux derniers tours seulement";
    TAssistant::clear();
    EXPECT_TRUE(TAssistant::getInstance().history().empty());
    TAssistant::config([](TAssistantConfig& c) { c.name = "Grace"; });
    EXPECT_EQ(TAssistant::name(), "Grace");
}

/* `TAiTools` : les modèles du serveur. */
class TAiToolsTest : public TModelerTest {
protected:
    struct Tools : TAiToolsDeepBase {
        bool available() const override { return true; }
        void call(const std::string& tool, const Json& args, const std::optional<TFile>& file, const std::function<void(const TAiResult&)>& result) override {
            if (tool == "panne") throw std::runtime_error("serveur muet");
            result(TAiResult::ok(tool + " " + args.dump() + (file ? " " + file->name() : "")));
        }
    };
    void TearDown() override { TAiTools::getInstance().engine(nullptr); }
    template <class F>
    static std::string text(F&& ask) { return answer<TAiResult>(ask).text().value_or("rien"); }
    using R = TAiTools::Result;
};

TEST_F(TAiToolsTest, sansMoteurChaqueOutilLeDit) {
    const TAiResult r = answer<TAiResult>([](const R& done) { TAiTools::language("bonjour", done); });
    EXPECT_FALSE(r.ok());
    EXPECT_EQ(r.error(), ABSENT);
    TAiResult direct = TAiResult::ok(1);
    TAiTools::getInstance().callDirect("ocr", Json::object(), std::nullopt, [&](const TAiResult& x) { direct = x; });
    EXPECT_EQ(direct.error(), ABSENT);
}

TEST_F(TAiToolsTest, chaqueOutilEnvoieSonNomEtSesArguments) {
    TAiTools::getInstance().engine(std::make_shared<Tools>());
    const TFile f("a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::transcribe(f, d); }), "transcribe {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::transcribe(f, "fr", d); }), R"(transcribe {"language":"fr"} a.png)");
    EXPECT_EQ(text([&](const R& d) { TAiTools::hasSpeech(f, d); }), "has_speech {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::language("été", d); }), R"(language {"text":"été"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::translate("a", "en", d); }), R"(translate {"text":"a","target":"en"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::translate("a", "en", "fr", d); }), R"(translate {"text":"a","target":"en","source":"fr"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::toxicity("a", d); }), R"(toxicity {"text":"a"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::embed("a", d); }), R"(embed {"text":"a"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::similarity("a", "b", d); }), R"(similarity {"text_a":"a","text_b":"b"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::ocr(f, d); }), "ocr {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::imageHash(f, d); }), "image_hash {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::describeImage(f, d); }), "describe_image {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::see(f, d); }), "see {} a.png");
    EXPECT_EQ(text([&](const R& d) { TAiTools::look(f, "Est-ce prêt ?", d); }), R"(look {"question":"Est-ce prêt ?"} a.png)");
    EXPECT_EQ(text([&](const R& d) { TAiTools::classifyImage(f, { "chat", "chien" }, d); }), R"(classify_image {"labels":["chat","chien"]} a.png)");
    EXPECT_EQ(text([&](const R& d) { TAiTools::summarize("a", d); }), R"(summarize {"text":"a","lang":"fr"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::classify("a", { "x", "y" }, d); }), R"(classify {"text":"a","labels":["x","y"]})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::draftReply("a", d); }), R"(draft_reply {"text":"a","lang":"fr"})");
    EXPECT_EQ(text([&](const R& d) { TAiTools::draftReply("a", "client", "en", d); }), R"(draft_reply {"text":"a","lang":"en","context":"client"})");
    EXPECT_EQ(answer<TAiResult>([](const R& d) { TAiTools::call("panne", Json::object(), d); }).error(), "serveur muet");
}

TEST_F(TAiToolsTest, leResultatSeLitSelonSaForme) {
    EXPECT_EQ(TAiResult::ok("2.5").number(), 2.5);
    EXPECT_EQ(TAiResult::ok(3).number(), 3.0);
    EXPECT_EQ(TAiResult::ok(true).boolean(), true);
    EXPECT_EQ(TAiResult::ok("false").boolean(), false);
    const TAiResult text = TAiResult::ok("salut"), object = TAiResult::ok(Json{ { "ok", true } }), list = TAiResult::ok(Json::array({ 1, 2 }));
    EXPECT_FALSE(text.number() || text.boolean());
    EXPECT_FALSE(object.text());
    EXPECT_EQ((*object.obj())["ok"], true);
    EXPECT_EQ(list.array()->size(), 2u);
    EXPECT_EQ(list.obj(), nullptr);
}

/* Les outils d'apprentissage passent leur travail au moteur ; sans lui, ils le disent. */
class TLearnTest : public TModelerTest {};

TEST_F(TLearnTest, sansMoteurAucunNApprend) {
    const TDataset data({ { 0, 1 }, { 1, 0 } }, { 1, 0 });
    TRecommender reco;
    TClassifier cls;
    TLearner learner;
    TNeuron neuron;
    TNeuralNet net;
    TDeepNet deep([](TDeepNet& n) { n.input = 2; n.layer(4); n.layer(1, TActivation::SIGMOID, 0.1); });
    EXPECT_FALSE(reco.available() || cls.available() || learner.available() || neuron.available() || net.available() || deep.available());
    for (const TReport& r : { reco.fit({ { 1, 2 } }), cls.train({ { "a", "b" } }), learner.fit(data), neuron.train(data), net.train(data), deep.train(data), deep.evaluate(data) }) {
        EXPECT_FALSE(r.ok);
        EXPECT_EQ(r.message, ABSENT);
    }
    EXPECT_TRUE(reco.recommend(1).empty());
    EXPECT_FALSE(cls.predict("a") || learner.predict({ 1 }) || neuron.predict({ 1 }) || net.predict({ 1 }) || deep.predict({ 1 }));
    ASSERT_EQ(deep.layers.size(), 2u);
    EXPECT_EQ(deep.layers[0].activation, TActivation::RELU);
    EXPECT_EQ(net.layers, (std::vector<int>{ 2, 4, 1 }));
}

TEST_F(TLearnTest, leMoteurRangeCeQuIlAppritDansLOutil) {
    struct Deep : TClassifierDeepBase {
        bool available() const override { return true; }
        TReport train(TClassifier& tool, const std::vector<TExample>& examples) override { tool.state = examples; return { true, 0.1, 1.0, 3, std::nullopt }; }
        std::optional<TPrediction> predict(TClassifier& tool, const std::string&) override { return TPrediction{ std::any_cast<std::vector<TExample>>(tool.state)[0].label, 0.6 }; }
    };
    auto& engine = TModeler::start().aiEngine();
    const auto usual = engine.classifierDeep;
    engine.classifierDeep = std::make_shared<Deep>();
    TClassifier cls([](TClassifier& c) { c.labels = { "bug" }; });
    EXPECT_TRUE(cls.train({ { "mon build échoue", "bug" } }).ok);
    ASSERT_TRUE(cls.predict("gradle plante"));
    EXPECT_EQ(cls.predict("gradle plante")->label, "bug");
    cls.threshold = 0.8;
    EXPECT_FALSE(cls.predict("gradle plante")) << "pas assez sûr";
    engine.classifierDeep = usual;
}

TEST_F(TLearnTest, unJeuDeDonneesSeCoupeEnDeux) {
    const TDataset data({ { 1 }, { 2 }, { 3 }, { 4 }, { 5 } }, { 1, 2, 3, 4, 5 });
    const auto [learn, check] = data.split(0.8);
    EXPECT_EQ(learn.size(), 4u);
    EXPECT_EQ(check.y, (std::vector<double>{ 5 }));
    EXPECT_EQ(data.split(2.0).second.size(), 0u);
    EXPECT_THROW(TDataset({ { 1 } }, {}), std::invalid_argument);
}
