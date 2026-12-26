/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#pragma once

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace ai::tambo::tmodeler {

using Bytes = std::vector<std::uint8_t>;

/** Clé absente, nœud inconnu, ou aucun moteur de sécurité branché : à corriger par l'application. */
class TSecurityError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
    /** Tant que `TModeler::start().security(...)` n'a rien branché. */
    [[noreturn]] static void absent();
};

/** Paire de clés, telles que le moteur les écrit. */
struct TKeyPair {
    std::string publicKey, privateKey;
};

/** Clés d'un nœud : [privateKey] n'existe que sur le nœud lui-même (jamais envoyée au serveur). */
struct TNodeKey {
    std::string id, publicKey;
    std::optional<std::string> privateKey;
    TNodeKey publicOnly() const { return { id, publicKey, std::nullopt }; }
};

// Les parties profondes, inactives par défaut : le moteur de sécurité les remplace.
// Les chiffrés d'étude contiennent n'importe quel caractère, sur 16 bits comme en Kotlin : TModeler les encode pour le stockage.

/** 1. Chiffrement symétrique d'étude : une clé partagée par toutes les applications. */
class TSymmetricDeepBase {
public:
    virtual ~TSymmetricDeepBase() = default;
    virtual bool available() const { return false; }
    virtual std::string generateKey() { TSecurityError::absent(); }
    virtual std::u16string encrypt(const std::u16string& clear, const std::string& key) { (void) clear; (void) key; TSecurityError::absent(); }
    virtual std::u16string decrypt(const std::u16string& cipher, const std::string& key) { (void) cipher; (void) key; TSecurityError::absent(); }
};

/** 2. Chiffrement asymétrique d'étude : écrit avec une clé, se lit avec l'autre. */
class TAsymmetricDeepBase {
public:
    virtual ~TAsymmetricDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TKeyPair generateKeys() { TSecurityError::absent(); }
    virtual std::u16string encrypt(const std::u16string& clear, const std::string& key) { (void) clear; (void) key; TSecurityError::absent(); }
    virtual std::u16string decrypt(const std::u16string& cipher, const std::string& key) { (void) cipher; (void) key; TSecurityError::absent(); }
};

/** 3. Hybride d'étude ; [to] nul : accès public, signé par [from]. */
class THybridDeepBase {
public:
    virtual ~THybridDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TKeyPair generateKeys() { TSecurityError::absent(); }
    virtual std::u16string encrypt(const std::u16string& clear, const TNodeKey& from, const TNodeKey* to, int level) { (void) clear; (void) from; (void) to; (void) level; TSecurityError::absent(); }
    /** Clair ; rien si illisible (mauvais destinataire, signature fausse). */
    virtual std::optional<std::u16string> decrypt(const std::u16string& cipher, const TNodeKey& from, const TNodeKey* to) { (void) cipher; (void) from; (void) to; TSecurityError::absent(); }
};

/** Hasard cryptographique, donné par la plateforme. */
class TRandomDeepBase {
public:
    virtual ~TRandomDeepBase() = default;
    virtual bool available() const { return false; }
    virtual Bytes bytes(int n) { (void) n; TSecurityError::absent(); }
};

/** 4. Empreinte (SHA-256, SHA-512). */
class THashDeepBase {
public:
    virtual ~THashDeepBase() = default;
    virtual bool available() const { return false; }
    virtual Bytes sha256(const Bytes& data) { (void) data; TSecurityError::absent(); }
    virtual Bytes sha512(const Bytes& data) { (void) data; TSecurityError::absent(); }
};

/** 5. Empreinte avec clé secrète (HMAC-SHA-256). */
class THmacDeepBase {
public:
    virtual ~THmacDeepBase() = default;
    virtual bool available() const { return false; }
    virtual Bytes sha256(const Bytes& key, const Bytes& data) { (void) key; (void) data; TSecurityError::absent(); }
};

/** 6. Mot de passe -> clé, lentement exprès (PBKDF2-HMAC-SHA-256). */
class TPasswordDeepBase {
public:
    virtual ~TPasswordDeepBase() = default;
    virtual bool available() const { return false; }
    virtual Bytes derive(const Bytes& password, const Bytes& salt, int iterations, int length) { (void) password; (void) salt; (void) iterations; (void) length; TSecurityError::absent(); }
};

/** 7. Chiffrement authentifié (ChaCha20-Poly1305) : nonce (12), chiffré, étiquette (16). */
class TCipherDeepBase {
public:
    virtual ~TCipherDeepBase() = default;
    virtual bool available() const { return false; }
    virtual Bytes encrypt(const Bytes& key, const Bytes& plain, const Bytes& aad = {}) { (void) key; (void) plain; (void) aad; TSecurityError::absent(); }
    /** Clair ; rien si le chiffré a été modifié ou si la clé est fausse. */
    virtual std::optional<Bytes> decrypt(const Bytes& key, const Bytes& sealed, const Bytes& aad = {}) { (void) key; (void) sealed; (void) aad; TSecurityError::absent(); }
};

/** 8. Échange de clés (X25519) : deux nœuds obtiennent le même secret sans l'envoyer. */
class TKeyExchangeDeepBase {
public:
    virtual ~TKeyExchangeDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TKeyPair generateKeys() { TSecurityError::absent(); }
    virtual Bytes shared(const Bytes& myPrivate, const Bytes& theirPublic) { (void) myPrivate; (void) theirPublic; TSecurityError::absent(); }
};

/** 9. Signature (Ed25519) : prouve l'auteur et l'intégrité, devant n'importe qui. */
class TSignDeepBase {
public:
    virtual ~TSignDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TKeyPair generateKeys() { TSecurityError::absent(); }
    virtual Bytes sign(const Bytes& privateKey, const Bytes& msg) { (void) privateKey; (void) msg; TSecurityError::absent(); }
    virtual bool verify(const Bytes& publicKey, const Bytes& msg, const Bytes& sig) { (void) publicKey; (void) msg; (void) sig; TSecurityError::absent(); }
};

/** 10. Boîte scellée entre nœuds ; [to] nul : public, signé par [from]. */
class TBoxDeepBase {
public:
    virtual ~TBoxDeepBase() = default;
    virtual bool available() const { return false; }
    virtual TKeyPair generateKeys() { TSecurityError::absent(); }
    virtual bool isPublicKey(const std::string& key) { (void) key; return false; }
    virtual Bytes seal(const Bytes& plain, const TNodeKey& from, const TNodeKey* to) { (void) plain; (void) from; (void) to; TSecurityError::absent(); }
    /** Clair ; rien si ce n'est pas le destinataire, si la signature est fausse ou si le chiffré a été modifié. */
    virtual std::optional<Bytes> open(const Bytes& sealed, const TNodeKey& from, const TNodeKey* to) { (void) sealed; (void) from; (void) to; TSecurityError::absent(); }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::security::core {
    using ::ai::tambo::tmodeler::TAsymmetricDeepBase;
    using ::ai::tambo::tmodeler::TBoxDeepBase;
    using ::ai::tambo::tmodeler::TCipherDeepBase;
    using ::ai::tambo::tmodeler::THashDeepBase;
    using ::ai::tambo::tmodeler::THmacDeepBase;
    using ::ai::tambo::tmodeler::THybridDeepBase;
    using ::ai::tambo::tmodeler::TKeyExchangeDeepBase;
    using ::ai::tambo::tmodeler::TKeyPair;
    using ::ai::tambo::tmodeler::TPasswordDeepBase;
    using ::ai::tambo::tmodeler::TRandomDeepBase;
    using ::ai::tambo::tmodeler::TSignDeepBase;
    using ::ai::tambo::tmodeler::TSymmetricDeepBase;
}
