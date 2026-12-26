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
#include <set>

#include <extension/security/TSecurityEngine.h>
#include <extension/security/core/TNode.h>
#include <security/TBlindIndex.h>
#include <security/THash.h>
#include <security/THmac.h>
#include <security/TKeyExchange.h>
#include <security/TKeyStore.h>
#include <security/TPassword.h>
#include <security/TSecurityTools.h>
#include <security/TSign.h>
#include "support/TestApp.h"

using namespace essais;

/* Les outils directs de la sécurité, avec un faux moteur (non sûr) : ce qu'ils promettent autour de lui. */

namespace {

Bytes bytes(const std::string& s) { return { s.begin(), s.end() }; }

/** Quatre octets qui dépendent de tous les autres. */
Bytes sum(const Bytes& data, std::uint32_t h = 2166136261u) {
    for (const std::uint8_t b : data) h = (h ^ b) * 16777619u;
    return { static_cast<std::uint8_t>(h >> 24), static_cast<std::uint8_t>(h >> 16), static_cast<std::uint8_t>(h >> 8), static_cast<std::uint8_t>(h) };
}

struct Hasard : TRandomDeepBase {
    int n = 0;
    bool available() const override { return true; }
    Bytes bytes(int count) override { Bytes r; for (int i = 0; i < count; i++) r.push_back(static_cast<std::uint8_t>(++n)); return r; }
};
struct Empreinte : THashDeepBase {
    bool available() const override { return true; }
    Bytes sha256(const Bytes& data) override { return sum(data); }
    Bytes sha512(const Bytes& data) override { Bytes r = sum(data), more = sum(r); r.insert(r.end(), more.begin(), more.end()); return r; }
};
struct EmpreinteCle : THmacDeepBase {
    bool available() const override { return true; }
    Bytes sha256(const Bytes& key, const Bytes& data) override { Bytes all = key; all.insert(all.end(), data.begin(), data.end()); return sum(all); }
};
struct MotDePasse : TPasswordDeepBase {
    std::vector<int> turns;
    bool available() const override { return true; }
    Bytes derive(const Bytes& password, const Bytes& salt, int iterations, int length) override {
        turns.push_back(iterations);
        Bytes all = password;
        all.insert(all.end(), salt.begin(), salt.end());
        all.push_back(static_cast<std::uint8_t>(iterations));
        Bytes r = sum(all);
        while (static_cast<int>(r.size()) < length) { const Bytes more = sum(r); r.insert(r.end(), more.begin(), more.end()); }
        r.resize(static_cast<std::size_t>(length));
        return r;
    }
};
struct Coffre : TCipherDeepBase {
    bool available() const override { return true; }
    Bytes encrypt(const Bytes& key, const Bytes& plain, const Bytes&) override { Bytes r = sum(key); r.insert(r.end(), plain.rbegin(), plain.rend()); return r; }
    std::optional<Bytes> decrypt(const Bytes& key, const Bytes& sealed, const Bytes&) override {
        const Bytes start = sum(key);
        if (sealed.size() < start.size() || !std::equal(start.begin(), start.end(), sealed.begin())) return std::nullopt;
        return Bytes(sealed.rbegin(), sealed.rend() - static_cast<std::ptrdiff_t>(start.size()));
    }
};
/** Le secret commun est la somme des deux clés ; la publique est la privée. */
struct Echange : TKeyExchangeDeepBase {
    std::uint8_t n = 0;
    bool available() const override { return true; }
    TKeyPair generateKeys() override { const std::string k = TSecurityEngine::b64({ ++n, 0 }); return { k, k }; }
    Bytes shared(const Bytes& a, const Bytes& b) override { return { static_cast<std::uint8_t>(a.at(0) + b.at(0)) }; }
};
struct Signature : TSignDeepBase {
    bool available() const override { return true; }
    TKeyPair generateKeys() override { const std::string k = TSecurityEngine::b64({ 9 }); return { k, k }; }
    Bytes sign(const Bytes& key, const Bytes& msg) override { Bytes all = key; all.insert(all.end(), msg.begin(), msg.end()); return sum(all); }
    bool verify(const Bytes& key, const Bytes& msg, const Bytes& sig) override { return sign(key, msg) == sig; }
};

} // namespace

class ToolsTest : public TModelerTest {
protected:
    void seed() override {
        engine->randomDeep = std::make_shared<Hasard>();
        engine->hashDeep = std::make_shared<Empreinte>();
        engine->hmacDeep = std::make_shared<EmpreinteCle>();
        engine->passwordDeep = password;
        engine->cipherDeep = std::make_shared<Coffre>();
        engine->keyExchangeDeep = std::make_shared<Echange>();
        engine->signDeep = std::make_shared<Signature>();
        engine->key("cle-partagee");
        TModeler::start().security(engine);
    }
    void TearDown() override { TPassword::iterations = turns; TModeler::start().security(std::make_shared<TSecurityEngine>()); }
    const std::shared_ptr<TSecurityEngine> engine = std::make_shared<TSecurityEngine>();
    const std::shared_ptr<MotDePasse> password = std::make_shared<MotDePasse>();
    const int turns = TPassword::iterations;
};

TEST_F(ToolsTest, sansMoteurChaqueOutilRefuse) {
    EXPECT_TRUE(THash::available() && THmac::available() && TPassword::available() && TKeyExchange::available() && TSign::available() && TBlindIndex::available() && TKeyStore::available());
    TModeler::start().security(std::make_shared<TSecurityEngine>());
    EXPECT_FALSE(THash::available() || THmac::available() || TPassword::available() || TKeyExchange::available() || TSign::available() || TBlindIndex::available() || TKeyStore::available());
    EXPECT_THROW(THash::of("x"), TSecurityError);
    EXPECT_THROW(THmac::key(), TSecurityError);
    EXPECT_THROW(TPassword::hash("x"), TSecurityError);
    EXPECT_THROW(TKeyExchange::keys(), TSecurityError);
    EXPECT_THROW(TSign::keys(), TSecurityError);
}

TEST_F(ToolsTest, uneEmpreinteSEcritEnHexadecimal) {
    EXPECT_EQ(THash::of(""), "811c9dc5");
    EXPECT_EQ(THash::of("texte"), THash::of(bytes("texte")));
    EXPECT_NE(THash::of("texte"), THash::of("texto"));
    EXPECT_EQ(THash::sha512("texte").size(), 16u);
}

TEST_F(ToolsTest, uneEmpreinteACleSeVerifie) {
    const std::string k = THmac::key(), mac = THmac::of("montant=100", k);
    EXPECT_EQ(TSecurityEngine::unb64(k).size(), 32u);
    EXPECT_NE(k, THmac::key());
    EXPECT_TRUE(THmac::verify("montant=100", k, mac));
    EXPECT_FALSE(THmac::verify("montant=900", k, mac));
    EXPECT_FALSE(THmac::verify("montant=100", THmac::key(), mac));
    EXPECT_FALSE(THmac::verify("montant=100", k, mac + "0"));
}

TEST_F(ToolsTest, unMotDePasseSeGardeSansLeGarder) {
    TPassword::iterations = 1000;
    const std::string stored = TPassword::hash("azerty");
    EXPECT_EQ(stored.rfind("pbkdf2-sha256$1000$", 0), 0u) << stored;
    EXPECT_EQ(stored.find("azerty"), std::string::npos);
    EXPECT_NE(stored, TPassword::hash("azerty")) << "un sel neuf à chaque fois";
    TPassword::iterations = 5;
    EXPECT_TRUE(TPassword::verify("azerty", stored));
    EXPECT_EQ(password->turns.back(), 1000) << "les tours sont ceux du mot de passe gardé";
    EXPECT_FALSE(TPassword::verify("Azerty", stored));
    for (const char* bad : { "", "azerty", "pbkdf2-sha256$x$AAAA$AAAA", "pbkdf2-sha256$10x$AAAA$AAAA", "md5$1000$AAAA$AAAA", "pbkdf2-sha256$1000$AAAA", "pbkdf2-sha256$1000$*$*" }) {
        EXPECT_FALSE(TPassword::verify("azerty", bad)) << bad;
    }
    const std::string salt = TSecurityEngine::b64(bytes("sel"));
    EXPECT_EQ(TPassword::key("azerty", salt), TPassword::key("azerty", salt));
    EXPECT_EQ(TSecurityEngine::unb64(TPassword::key("azerty", salt)).size(), 32u);
}

TEST_F(ToolsTest, deuxNoeudsCalculentLeMemeSecret) {
    const TKeyPair a = TKeyExchange::keys(), b = TKeyExchange::keys(), c = TKeyExchange::keys();
    EXPECT_EQ(TKeyExchange::shared(a.privateKey, b.publicKey), TKeyExchange::shared(b.privateKey, a.publicKey));
    EXPECT_NE(TKeyExchange::shared(a.privateKey, b.publicKey), TKeyExchange::shared(a.privateKey, c.publicKey));
}

TEST_F(ToolsTest, uneSignatureProuveLAuteur) {
    const TKeyPair k = TSign::keys();
    const std::string s = TSign::sign("contrat", k.privateKey);
    EXPECT_TRUE(TSign::verify("contrat", s, k.publicKey));
    EXPECT_FALSE(TSign::verify("contrat modifié", s, k.publicKey));
    EXPECT_FALSE(TSign::verify("contrat", "*** illisible ***", k.publicKey));
}

TEST_F(ToolsTest, unIndexAveugleRetrouveSansReveler) {
    EXPECT_EQ(TBlindIndex::of("a@b.c"), TBlindIndex::of("a@b.c"));
    EXPECT_NE(TBlindIndex::of("a@b.c"), TBlindIndex::of("a@b.d"));
    EXPECT_EQ(TBlindIndex::of("a@b.c").find("a@b"), std::string::npos);
    EXPECT_NE(TBlindIndex::of("a@b.c", TSecurityEngine::b64(bytes("autre"))), TBlindIndex::of("a@b.c"));
}

TEST_F(ToolsTest, leTrousseauSeRechargeAvecSonMotDePasse) {
    const std::string blob = TKeyStore::exportKeys("secret");
    EXPECT_EQ(blob.rfind("tk1:", 0), 0u) << blob;
    EXPECT_FALSE(TKeyStore::importKeys(blob, "autre"));
    EXPECT_FALSE(TKeyStore::importKeys("n'importe quoi", "secret"));
    EXPECT_TRUE(TKeyStore::importKeys(blob, "secret"));
}

TEST_F(ToolsTest, chaqueLimiteDesigneUnOutilQuiExiste) {
    const auto& all = TSecurity::tools();
    ASSERT_EQ(all.size(), 16u);
    std::set<std::string> names;
    for (std::size_t i = 0; i < all.size(); i++) {
        EXPECT_EQ(all[i].rank, static_cast<int>(i) + 1);
        EXPECT_FALSE(all[i].purpose.empty() || all[i].algorithm.empty() || all[i].usage.empty()) << all[i].name;
        EXPECT_TRUE(names.insert(all[i].name).second) << all[i].name;
        EXPECT_EQ(TSecurityTools::next(all[i].name).size(), all[i].next().size()) << all[i].name;
    }
    EXPECT_EQ(std::count_if(all.begin(), all.end(), [](const TToolInfo& t) { return t.planned; }), 4);
}

TEST_F(ToolsTest, uneLeconDitQuelOutilPrendreEnsuite) {
    EXPECT_EQ(TSecurityTools::info(TBox())->name, "TBox");
    EXPECT_EQ(TSecurityTools::info("rien"), nullptr);
    EXPECT_EQ(TSecurityTools::info("TSymmetric")->next(), (Textes{ "TCipher", "TKeyExchange", "TBlindIndex" }));
    EXPECT_EQ(of(TSecurityTools::next(THybrid()), [](auto& t) { return t.name; }), (Textes{ "TBox", "TSign" }));
    EXPECT_EQ(TSecurity::lesson("rien"), "Outil inconnu : rien");
    EXPECT_EQ(TSecurity::lesson(TSymmetric()).rfind("1. TSymmetric (étude : jamais en production)\nBut : Cacher un texte", 0), 0u);
    const std::string lesson = TSecurity::lesson("TBlindIndex");
    EXPECT_NE(lesson.find("\nLimites :\n - Révèle quelles lignes ont la même valeur"), std::string::npos) << lesson;
    EXPECT_NE(lesson.find("(compromis assumé)"), std::string::npos);
    EXPECT_NE(TSecurity::lesson("THash").find(" -> prends THmac"), std::string::npos);
    EXPECT_NE(TSecurity::lesson("TArgon2").find("(prévu)"), std::string::npos);
}
