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

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "../../security/TSecure.h"
#include "core/TSecurityDeepBase.h"

namespace ai::tambo::tmodeler {

/**
 * Le moteur de sécurité. La face publique (`field.secure(...)`, `TSecurity`, `THash`, `TCipher`, `TBox`…) lui confie le travail ;
 * ses parties profondes sont inactives par défaut et se branchent au démarrage : `TModeler::start().security(...)`.
 *
 * Une valeur chiffrée se décrit elle-même, et se lit de la même façon depuis Kotlin :
 * - `tv1:s:<b64>` symétrique d'étude ;
 * - `tv1:a:<from>:<to>:<b64 pour to>:<b64 pour from>` asymétrique d'étude (`to` vide : signé, lisible par tous) ;
 * - `tv1:h:...` hybride d'étude, même forme ;
 * - `tv1:c:<b64>` TCipher ;
 * - `tv1:b:<from>:<to>:<b64>[:<b64 copie émetteur>]` TBox.
 */
class TSecurityEngine {
public:
    virtual ~TSecurityEngine() = default;

    /** Appelé pour protéger un modèle ; celui-ci le note seulement dans le journal. */
    virtual void protect(TBaseModel& model);
    /** Appelé avant de donner accès à un modèle ; celui-ci le note seulement dans le journal. */
    virtual void authorize(TBaseModel& model);

    // ------------------------------------------------------------ parties profondes
    std::shared_ptr<TSymmetricDeepBase> symmetricDeep = std::make_shared<TSymmetricDeepBase>();
    std::shared_ptr<TAsymmetricDeepBase> asymmetricDeep = std::make_shared<TAsymmetricDeepBase>();
    std::shared_ptr<THybridDeepBase> hybridDeep = std::make_shared<THybridDeepBase>();
    std::shared_ptr<TRandomDeepBase> randomDeep = std::make_shared<TRandomDeepBase>();
    std::shared_ptr<THashDeepBase> hashDeep = std::make_shared<THashDeepBase>();
    std::shared_ptr<THmacDeepBase> hmacDeep = std::make_shared<THmacDeepBase>();
    std::shared_ptr<TPasswordDeepBase> passwordDeep = std::make_shared<TPasswordDeepBase>();
    std::shared_ptr<TCipherDeepBase> cipherDeep = std::make_shared<TCipherDeepBase>();
    std::shared_ptr<TKeyExchangeDeepBase> keyExchangeDeep = std::make_shared<TKeyExchangeDeepBase>();
    std::shared_ptr<TSignDeepBase> signDeep = std::make_shared<TSignDeepBase>();
    std::shared_ptr<TBoxDeepBase> boxDeep = std::make_shared<TBoxDeepBase>();

    // ------------------------------------------------------------ réglé au démarrage
    /** La clé de l'application, la même dans toutes les applications (TCipher et TBlindIndex en dérivent la leur). */
    TSecurityEngine& key(const std::string& v);
    /** Le nœud connecté ; vide tant que personne ne l'est. */
    std::string me() const;
    TNodeKey me(const TNodeRef& node);
    /** Clés d'un nœud local : créées au premier appel ; la privée ne quitte pas l'appareil. */
    TNodeKey keys(const TNodeRef& node, const TSecure& scheme = TAsymmetric());
    std::string publicKey(const TNodeRef& node, const TSecure& scheme = TAsymmetric());
    TSecurityEngine& know(const TNodeRef& node, const std::string& publicKey);

    // ------------------------------------------------------------ chiffrer, déchiffrer
    static bool isSealed(const std::string& value) { return value.compare(0, PREFIX.size(), PREFIX) == 0; }
    /** Chiffre [clear] avec ce système ; [to] : destinataire, vide = signé par l'émetteur. */
    std::string seal(const std::string& clear, const TSecure& scheme, const std::string& to = "");
    /**
     * Texte clair lu par [reader] (vide : le nœud connecté) ; rien s'il n'a pas le droit de lire, ou si la valeur a été modifiée.
     * Une valeur non chiffrée (valeur par défaut, ancienne donnée) est rendue telle quelle.
     */
    std::optional<std::string> open(const std::string& value, const std::string& reader = "");

    /** Clé de 32 octets dérivée de la clé de l'application : une par usage. */
    Bytes derivedKey(const std::string& purpose);
    /** Index aveugle : même valeur -> même index (filtre `==`), sans révéler la valeur. */
    std::string blindIndex(const std::string& value);
    std::string blindIndex(const std::string& value, const Bytes& key);

    /** Clés privées locales, chiffrées par un mot de passe. */
    std::string exportKeys(const std::string& password);
    /** Recharge un trousseau exporté ; faux si le mot de passe est faux ou le contenu modifié. */
    bool importKeys(const std::string& blob, const std::string& password);

    static const std::string PREFIX, STORE_PREFIX;
    static constexpr int DERIVE_ITERATIONS = 20000;
    static constexpr int STORE_ITERATIONS = 100000;

    static std::string b64(const Bytes& bytes);
    /** Lève `std::invalid_argument` si ce n'est pas du Base64. */
    static Bytes unb64(const std::string& s);
    static std::string hex(const Bytes& bytes);
    static Bytes bytes(const std::string& text) { return Bytes(text.begin(), text.end()); }
    static std::string text(const Bytes& b) { return std::string(b.begin(), b.end()); }
    /** Un texte d'étude, 2 octets par caractère, puis Base64. */
    static std::string pack(const std::u16string& s);
    static std::u16string unpack(const std::string& s);

private:
    std::string sharedKey() const;
    TNodeKey localKeys(const std::string& id, const std::string& family);
    TNodeKey known(const std::string& family, const std::string& id) const;
    std::optional<TNodeKey> local(const std::string& family, const std::string& id) const;
    std::string code(char kind, const std::string& clear, const TNodeKey& from, const TNodeKey* to, int level);
    std::string graph(char kind, const std::string& family, const std::string& clear, const std::string& to, int level);
    std::optional<std::string> openGraph(const std::vector<std::string>& parts, const std::string& reader);

    mutable std::recursive_mutex _lock;
    std::optional<std::string> _key;
    std::string _me;
    /** Une paire de clés par famille et par nœud ; rangée dans l'ordre où elles sont arrivées. */
    std::vector<std::pair<std::string, TNodeKey>> _keyring;
    std::map<std::string, Bytes> _derived;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::security {
    using ::ai::tambo::tmodeler::TSecurityEngine;
}
