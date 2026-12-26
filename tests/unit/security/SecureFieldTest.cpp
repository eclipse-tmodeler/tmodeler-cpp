/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <extension/security/TSecurityEngine.h>
#include "support/TestApp.h"

using namespace essais;

/* Les champs chiffrés, avec un faux moteur (réversible, non sûr) : le vrai est fourni par TVault. */

namespace {

using Texte = std::u16string;

Texte u(const std::string& s) { return Texte(s.begin(), s.end()); }
Texte envers(const Texte& s) { return Texte(s.rbegin(), s.rend()); }

/** Chiffre de façon lisible, pour vérifier qui a le droit de lire. */
struct FauxSymetrique : TSymmetricDeepBase {
    bool available() const override { return true; }
    Texte encrypt(const Texte& clear, const std::string& key) override { return u("S[" + key + "]") + envers(clear); }
    Texte decrypt(const Texte& cipher, const std::string& key) override {
        const Texte start = u("S[" + key + "]");
        if (cipher.compare(0, start.size(), start) != 0) throw std::logic_error("mauvaise clé");
        return envers(cipher.substr(start.size()));
    }
};

/** pubN chiffre, privN lit ; privN signe, pubN lit. */
struct FauxAsymetrique : TAsymmetricDeepBase {
    int n = 0;
    bool available() const override { return true; }
    TKeyPair generateKeys() override { n++; return { "pub" + std::to_string(n), "priv" + std::to_string(n) }; }
    Texte encrypt(const Texte& clear, const std::string& key) override { return u("A[" + key + "]") + envers(clear); }
    Texte decrypt(const Texte& cipher, const std::string& key) override {
        const Texte start = u("A[" + (key.rfind("pub", 0) == 0 ? "priv" + key.substr(3) : "pub" + key.substr(4)) + "]");
        if (cipher.compare(0, start.size(), start) != 0) throw std::logic_error("mauvaise clé");
        return envers(cipher.substr(start.size()));
    }
};

struct FauxHybride : THybridDeepBase {
    int n = 0;
    static Texte start(const TNodeKey& from, const TNodeKey* to) { return u("H[" + from.id + ">" + (to ? to->id : "") + "]"); }
    bool available() const override { return true; }
    TKeyPair generateKeys() override { n++; return { "hpub" + std::to_string(n), "hpriv" + std::to_string(n) }; }
    Texte encrypt(const Texte& clear, const TNodeKey& from, const TNodeKey* to, int) override { return start(from, to) + envers(clear); }
    std::optional<Texte> decrypt(const Texte& cipher, const TNodeKey& from, const TNodeKey* to) override {
        const Texte s = start(from, to);
        if (cipher.compare(0, s.size(), s) != 0) return std::nullopt;
        return envers(cipher.substr(s.size()));
    }
};

std::shared_ptr<TSecurityEngine> faux() {
    auto e = std::make_shared<TSecurityEngine>();
    e->symmetricDeep = std::make_shared<FauxSymetrique>();
    e->asymmetricDeep = std::make_shared<FauxAsymetrique>();
    e->hybridDeep = std::make_shared<FauxHybride>();
    return e;
}

std::string brut(const BaseField& f) { return cellText(f.getValue()); }
bool chiffre(const BaseField& f, const std::string& start = "tv1:s:") { return brut(f).rfind(start, 0) == 0; }

} // namespace

class SecureFieldTest : public TModelerTest {
protected:
    std::shared_ptr<TSecurityEngine> engine = faux();
    void seed() override {
        engine->key("cle-partagee");
        TModeler::start().security(engine);
        inData([] { SecretNote::tms.clear(); Safe::tms.clear(); Wallet::tms.clear(); });
    }
};

TEST_F(SecureFieldTest, symetriqueEcritChiffreEtSeLitEnClair) {
    SecretNote m;
    m.content = "Texte clair, été 日本";
    m.amount = 42;
    m.rate = 3.5;
    m.flag = true;
    EXPECT_EQ(m.content.get(), "Texte clair, été 日本");
    EXPECT_EQ(m.amount.get(), 42);
    EXPECT_EQ(m.rate.get(), 3.5);
    EXPECT_TRUE(m.flag.get());
    // ce qui part en base ou au serveur : uniquement le chiffré
    EXPECT_TRUE(chiffre(m.content) && chiffre(m.amount) && chiffre(m.rate) && chiffre(m.flag));
    EXPECT_EQ(brut(m.content).find("Texte clair"), std::string::npos);
}

TEST_F(SecureFieldTest, symetriqueParLaBase) {
    const std::int64_t key = inData([] { SecretNote n; n.content = "secret en base"; n.amount = 7; n.flag = true; n.save(); return n._id.get(); });
    const SecretNote read = inData([&] { return SecretNote::tms.getByKey(key); });
    EXPECT_EQ(read.content.get(), "secret en base");
    EXPECT_EQ(read.amount.get(), 7);
    EXPECT_TRUE(read.flag.get());
    EXPECT_TRUE(chiffre(read.content));
    const auto stored = SecretNote::tms.db()->rows(SecretNote::tms.name(), { "content", "amount", "flag" }, Tx());
    ASSERT_EQ(stored.size(), 1u);
    for (const Tany& v : stored[0]) EXPECT_EQ(cellText(v).rfind("tv1:s:", 0), 0u) << cellText(v);
}

TEST_F(SecureFieldTest, uneRegleJugeLaValeurClaireEtLErreurNeLaMontreJamais) {
    EXPECT_EQ(errorIn(Safe::tms, [] { Safe s; s.code = 42; s.save(); }).message, "Safe.code : règle code >= 100");
    EXPECT_FALSE(errorIn(Safe::tms, [] { Safe s; s.code = 142; s.save(); }));
    EXPECT_EQ(inData([] { return of(Safe::tms.all(), [](auto& s) { return s.code.get(); }); }), (std::vector<std::int64_t>{ 142 }));
}

TEST_F(SecureFieldTest, lesChampsChiffresDAvance) {
    const std::int64_t key = inData([] { Wallet w; w.phone = "0102030405"; w.pin = 4321; w.balance = 12.5; w.open = false; w.save(); return w._id.get(); });
    const Wallet w = inData([&] { return Wallet::tms.getByKey(key); });
    EXPECT_TRUE(w.phone.get() == "0102030405" && w.pin.get() == 4321 && w.balance.get() == 12.5 && !w.open.get());
    EXPECT_TRUE(chiffre(w.phone) && chiffre(w.pin) && chiffre(w.balance) && chiffre(w.open));
    EXPECT_EQ(errorIn(Wallet::tms, [] { Wallet w; w.phone = "01"; w.pin = 12; w.save(); }).message, "Wallet.pin : règle pin >= 1000");
    EXPECT_NE(errorIn(Wallet::tms, [] { Wallet w; w.pin = 1234; w.save(); }).message, "") << "phone est obligatoire";
}

TEST_F(SecureFieldTest, uneValeurParDefautSeLitSansChiffrement) { EXPECT_FALSE(SecretNote().flag.get()); }

TEST_F(SecureFieldTest, asymetriqueDUnUtilisateurAUnAutre) {
    TSecurity::keys("user:2");                      // ses clés sont sur cet appareil, pour l'essai
    TSecurity::me("user:1");
    SecretNote m;
    m.dm = secure("Bonjour user2", "user:2");
    EXPECT_EQ(m.dm.read("user:2"), "Bonjour user2");
    EXPECT_EQ(m.dm.get(), "Bonjour user2") << "l'émetteur relit son message";
    TSecurity::keys("user:3");
    EXPECT_EQ(m.dm.read("user:3"), std::nullopt) << "un tiers ne lit pas";
    TSecurity::me("user:2");
    EXPECT_EQ(m.dm.get(), "Bonjour user2") << "connecté en user2, il lit directement";
}

TEST_F(SecureFieldTest, asymetriqueSansDestinataireSigneEtLisibleParTous) {
    TSecurity::me("user:1");
    SecretNote m;
    m.dm = "annonce";
    TSecurity::keys("user:9");
    EXPECT_EQ(m.dm.read("user:9"), "annonce");
}

TEST_F(SecureFieldTest, asymetriqueAvecUneClePubliqueDistribuee) {
    TSecurityEngine other;
    other.asymmetricDeep = engine->asymmetricDeep;
    const std::string bob = other.keys("user:bob").publicKey;       // bob est sur un autre appareil
    TSecurity::me("user:alice");
    TSecurity::know("user:bob", bob);
    SecretNote m;
    m.dm.to("user:bob") = "pour bob";
    EXPECT_EQ(m.dm.get(), "pour bob") << "alice relit";
    EXPECT_EQ(m.dm.read("user:bob"), std::nullopt) << "ici, pas la clé privée de bob";
}

TEST_F(SecureFieldTest, hybrideMemeUsage) {
    TSecurity::keys("user:2", THybrid());
    TSecurity::me("user:1");
    SecretNote m;
    m.mail = secure("courrier", "user:2");
    EXPECT_EQ(m.mail.read("user:2"), "courrier");
    EXPECT_EQ(m.mail.get(), "courrier");
    EXPECT_TRUE(chiffre(m.mail, "tv1:h:user%3A1:user%3A2:")) << brut(m.mail);
}
