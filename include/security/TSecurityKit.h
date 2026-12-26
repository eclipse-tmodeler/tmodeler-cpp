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

#include <optional>
#include <string>
#include "../extension/security/core/TSecurityDeepBase.h"

namespace ai::tambo::tmodeler {

// Les outils directs de la sécurité. Le travail est fait par le moteur branché (`TModeler::start().security(...)`) ; sans lui,
// `available()` est faux et chaque appel lève une `TSecurityError`. Leurs limites : `TSecurity::lesson("THash")`.

/**
 * 4. Empreinte SHA-256 : `THash::of("texte")` rend 64 caractères hexadécimaux. Même texte, même empreinte ; un caractère changé, empreinte
 * méconnaissable ; on ne peut pas remonter au texte. Sert à vérifier qu'un fichier ou un message n'a pas changé.
 */
class THash {
public:
    static bool available();
    static std::string of(const std::string& text) { return of(Bytes(text.begin(), text.end())); }
    static std::string of(const Bytes& bytes);
    /** SHA-512 : 128 caractères. */
    static std::string sha512(const std::string& text);
};

/**
 * 5. Empreinte avec clé secrète (HMAC-SHA-256) : seul qui a la clé peut la produire ou la vérifier.
 *
 *     const std::string k = THmac::key(), mac = THmac::of("montant=100", k);
 *     THmac::verify("montant=100", k, mac);            // vrai ; faux si le texte a changé
 */
class THmac {
public:
    static bool available();
    /** Une nouvelle clé de 32 octets au hasard (Base64). */
    static std::string key();
    static std::string of(const std::string& text, const std::string& key);
    /** Compare en temps constant. */
    static bool verify(const std::string& text, const std::string& key, const std::string& mac);
};

/**
 * 6. Mots de passe (PBKDF2-HMAC-SHA-256, sel au hasard, lent exprès) : `TPassword::hash("azerty")` se garde en base, jamais le mot de
 * passe ; `TPassword::verify("azerty", stored)`. Forme : `pbkdf2-sha256$<tours>$<sel b64>$<empreinte b64>`.
 */
class TPassword {
public:
    /** Le nombre de tours : plus il est grand, plus chaque essai d'un attaquant coûte cher. */
    static int iterations;
    static bool available();
    static std::string hash(const std::string& password);
    static bool verify(const std::string& password, const std::string& stored);
    /** Une clé de 32 octets (Base64) tirée d'un mot de passe et d'un sel (Base64), par exemple pour `TCipher::encrypt`. */
    static std::string key(const std::string& password, const std::string& salt);
};

/**
 * 8. Échange de clés X25519 : deux nœuds calculent le même secret sans jamais l'envoyer.
 *
 *     const TKeyPair a = TKeyExchange::keys(), b = TKeyExchange::keys();         // chacun publie sa clé publique
 *     TKeyExchange::shared(a.privateKey, b.publicKey) == TKeyExchange::shared(b.privateKey, a.publicKey);
 *
 * Le secret (Base64, 32 octets) sert de clé à `TCipher::encrypt`.
 */
class TKeyExchange {
public:
    static bool available();
    static TKeyPair keys();
    static std::string shared(const std::string& myPrivate, const std::string& theirPublic);
};

/** 9. Signature Ed25519 : prouve qui a écrit et que rien n'a changé, devant n'importe qui (clé publique). */
class TSign {
public:
    static bool available();
    static TKeyPair keys();
    static std::string sign(const std::string& text, const std::string& privateKey);
    /** Faux si un seul caractère a changé, ou si la signature est illisible. */
    static bool verify(const std::string& text, const std::string& signature, const std::string& publicKey);
};

/**
 * 11. Index aveugle : filtrer avec `==` sur une valeur chiffrée, sans la révéler au serveur. Une seconde colonne garde l'empreinte à clé de
 * la valeur : même valeur, même index.
 *
 *     u.email = "a@b.c"; u.emailIndex = TBlindIndex::of("a@b.c");
 *     User::tms.filter([](auto& u) { return u.emailIndex == TBlindIndex::of("a@b.c"); });
 *
 * La valeur est prise telle quelle : la normaliser avant au besoin (sans espaces, en minuscules).
 */
class TBlindIndex {
public:
    static bool available();
    /** Avec la clé dérivée de celle de l'application, ou avec [key] (Base64). */
    static std::string of(const std::string& value);
    static std::string of(const std::string& value, const std::string& key);
};

/**
 * 12. Trousseau protégé : sauvegarder et recharger les clés privées des nœuds de l'appareil. Elles vivent en mémoire ; [exportKeys] les
 * chiffre avec un mot de passe (PBKDF2 et ChaCha20-Poly1305) pour les garder où l'on veut, [importKeys] les recharge au démarrage suivant.
 */
class TKeyStore {
public:
    static bool available();
    /** `tk1:…` */
    static std::string exportKeys(const std::string& password);
    /** Faux si le mot de passe est faux, ou le contenu modifié. */
    static bool importKeys(const std::string& blob, const std::string& password);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::security {
    using ::ai::tambo::tmodeler::TBlindIndex;
    using ::ai::tambo::tmodeler::THash;
    using ::ai::tambo::tmodeler::THmac;
    using ::ai::tambo::tmodeler::TKeyExchange;
    using ::ai::tambo::tmodeler::TKeyStore;
    using ::ai::tambo::tmodeler::TPassword;
    using ::ai::tambo::tmodeler::TSign;
}
