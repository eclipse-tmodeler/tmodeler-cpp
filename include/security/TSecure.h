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
#include <string>
#include <vector>

#include "../extension/security/core/TSecurityDeepBase.h"

namespace ai::tambo::tmodeler {

class TBaseModel;
struct TToolInfo;

/**
 * Système de sécurité d'un champ : `TextField content = TextField().secure(TSymmetric());`.
 * Le champ chiffre à l'écriture (`m.content = "clair"`) et déchiffre à la lecture (`m.content.get()`) ;
 * la base locale, la synchro et le serveur ne voient que le chiffré.
 * Le travail réel est fait par le moteur branché : `TModeler::start().security(...)`.
 */
class TSecure {
public:
    virtual ~TSecure() = default;
};

/** Une clé partagée, posée au démarrage : toutes les applications qui ont la clé lisent. */
class TSymmetric : public TSecure {};

/**
 * Graphe de nœuds : chaque nœud (utilisateur, appareil, groupe… n'importe quoi) a sa paire de clés ;
 * la publique se distribue, la privée reste sur l'appareil.
 *
 *     TSecurity::me(user1);                          // nœud connecté
 *     m.content = secure("Bonjour", user2);          // user1 -> user2
 *     std::string clair = m.content.get();           // lu par user2 (ou user1, l'émetteur)
 *
 * Sans destinataire, le texte est signé par l'émetteur : tout le monde lit, seul lui a pu l'écrire.
 */
class TAsymmetric : public TSecure {};

/** Asymétrique + signature + symétrique ; même usage que [TAsymmetric]. */
class THybrid : public TSecure {
public:
    static constexpr int LOW = 0, MEDIUM = 1, HIGH = 2;
    explicit THybrid(int level = HIGH) : level(level) {}
    int level;
};

/** Un nœud du graphe, donné par son objet, ses clés ou son identifiant. */
class TNodeRef {
public:
    TNodeRef(std::string id) : id(std::move(id)) {}
    TNodeRef(const char* id) : id(id) {}
    TNodeRef(const TNodeKey& key) : id(key.id) {}
    TNodeRef(const TBaseModel& model);
    std::string id;
};

/**
 * Chiffrement authentifié avec la clé de l'application : remplace [TSymmetric].
 * Champ : `TextField content = TextField().secure(TCipher());`. Outil direct : `TCipher::encrypt("…")`, `TCipher::decrypt(c)`.
 * Deux textes égaux donnent deux chiffrés différents ; le moindre octet modifié est détecté : la lecture ne rend rien.
 */
class TCipher : public TSecure {
public:
    static bool available();
    /** Nouvelle clé aléatoire de 32 octets (Base64), pour chiffrer hors de la clé de l'application. */
    static std::string key();
    static std::string encrypt(const std::string& text);
    static std::string encrypt(const std::string& text, const std::string& key);
    /** Clair ; rien si le chiffré a été modifié ou si la clé est fausse. */
    static std::optional<std::string> decrypt(const std::string& cipher);
    static std::optional<std::string> decrypt(const std::string& cipher, const std::string& key);
};

/**
 * Boîte scellée entre nœuds du graphe : remplace [TAsymmetric] et [THybrid]. Chiffrée, authentifiée et signée par l'émetteur.
 * Même usage : `TextField content = TextField().secure(TBox());`, `TSecurity::me(user1)`, `m.content = secure("…", user2)`.
 */
class TBox : public TSecure {
public:
    static bool available();
    /** Scelle [text] du nœud connecté vers [to] ; sans destinataire : public, signé par l'émetteur. */
    static std::string seal(const std::string& text);
    static std::string seal(const std::string& text, const TNodeRef& to);
    /** Clair pour le nœud connecté, ou pour [reader] ; rien s'il n'a pas le droit de lire. */
    static std::optional<std::string> open(const std::string& box);
    static std::optional<std::string> open(const std::string& box, const TNodeRef& reader);
};

/** La façade de la sécurité ; le moteur est celui posé par `TModeler::start().security(...)`. */
class TSecurity {
public:
    /** Le nœud connecté (lit et signe) ; ses clés sont créées si besoin. */
    static TNodeKey me(const TNodeRef& node);
    /** Clés d'un nœud local pour ce système (créées si absentes) : `TSecurity::keys(user, TBox())`. */
    static TNodeKey keys(const TNodeRef& node, const TSecure& scheme = TAsymmetric());
    /** Clé publique à distribuer. */
    static std::string publicKey(const TNodeRef& node, const TSecure& scheme = TAsymmetric());
    /** Enregistre la clé publique d'un autre nœud (le système se reconnaît au format de la clé). */
    static void know(const TNodeRef& node, const std::string& publicKey);
    static std::string nodeId(const TNodeRef& node) { return node.id; }
    /** La boîte à outils : chaque outil, son but, ses limites, et celui qui les lève ([TSecurityTools]). */
    static const std::vector<TToolInfo>& tools();
    /** La leçon d'un outil : `lesson("THash")`, `lesson(TCipher())`. */
    static std::string lesson(const std::string& tool);
    static std::string lesson(const TSecure& tool);
};

/** Le début d'une valeur écrite par [secure] : le destinataire suit, puis le texte. */
extern const std::string TV_PENDING;

/** Valeur à écrire dans un champ sécurisé, pour [to] : `m.content = secure("Bonjour", user2)`. Le champ la chiffre avec son propre système. */
std::string secure(const std::string& value, const TNodeRef& to);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::security {
    using ::ai::tambo::tmodeler::secure;
    using ::ai::tambo::tmodeler::TAsymmetric;
    using ::ai::tambo::tmodeler::TBox;
    using ::ai::tambo::tmodeler::TCipher;
    using ::ai::tambo::tmodeler::THybrid;
    using ::ai::tambo::tmodeler::TNodeKey;
    using ::ai::tambo::tmodeler::TSecure;
    using ::ai::tambo::tmodeler::TSecurity;
    using ::ai::tambo::tmodeler::TSymmetric;
}
