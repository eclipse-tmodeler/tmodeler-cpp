/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "security/TSecurityTools.h"
#include <algorithm>
#include "security/TSecure.h"

namespace ai::tambo::tmodeler {

std::vector<std::string> TToolInfo::next() const {
    std::vector<std::string> r;
    for (const TLimit& l : limits) if (l.solvedBy && std::find(r.begin(), r.end(), *l.solvedBy) == r.end()) r.push_back(*l.solvedBy);
    return r;
}

const std::vector<TToolInfo>& TSecurityTools::all() {
    const auto none = std::nullopt;
    static const auto* tools = new std::vector<TToolInfo>{
        {
            1, "TSymmetric", "Cacher un texte avec une clé partagée par toutes les apps.",
            "XOR avec la clé répétée (exemple d'étude)", TLevel::STUDY,
            "TextField content = TextField().secure(TSymmetric());",
            {
                { "La clé se répète : avec un seul texte clair connu, on retrouve la clé.", "TCipher" },
                { "Aucune intégrité : on peut changer le chiffré sans que personne ne le voie.", "TCipher" },
                { "Deux textes égaux donnent deux chiffrés égaux : les doublons se voient.", "TCipher" },
                { "La clé doit être donnée à l'avance à toutes les apps.", "TKeyExchange" },
                { "Pas de filtre eq sur le champ chiffré.", "TBlindIndex" },
            },
        },
        {
            2, "TAsymmetric", "Écrire à un nœud précis du graphe : clé publique distribuée, clé privée gardée.",
            "RSA à petites clés, caractère par caractère (exemple d'étude)", TLevel::STUDY,
            "TextField content = TextField().secure(TAsymmetric()); m.content = secure(\"…\", user2);",
            {
                { "Clés minuscules : on les casse en quelques secondes.", "TBox" },
                { "Chaque caractère est chiffré seul et sans hasard : l'analyse de fréquence lit le texte.", "TBox" },
                { "Les clés des nœuds ne vivent qu'en mémoire : perdues à l'arrêt de l'app.", "TKeyStore" },
            },
        },
        {
            3, "THybrid", "Asymétrique pour la clé, symétrique pour le texte, signature de l'émetteur.",
            "RSA d'étude + XOR d'étude", TLevel::STUDY,
            "TextField content = TextField().secure(THybrid());",
            {
                { "Hérite des faiblesses du RSA et du XOR d'étude.", "TBox" },
                { "La signature d'étude se falsifie.", "TSign" },
            },
        },
        {
            4, "THash", "Empreinte : vérifier qu'un texte ou un fichier n'a pas changé.",
            "SHA-256", TLevel::SOLID,
            "THash::of(\"texte\")",
            {
                { "Pas de secret : n'importe qui recalcule l'empreinte d'un texte modifié.", "THmac" },
                { "Trop rapide pour des mots de passe : des milliards d'essais par seconde.", "TPassword" },
            },
        },
        {
            5, "THmac", "Empreinte avec clé secrète : seul qui a la clé produit ou vérifie.",
            "HMAC-SHA-256", TLevel::SOLID,
            "THmac::of(\"texte\", key) ; THmac::verify(\"texte\", key, mac)",
            {
                { "Clé partagée : celui qui vérifie peut aussi fabriquer ; aucune preuve devant un tiers.", "TSign" },
                { "Ne cache pas le contenu.", "TCipher" },
            },
        },
        {
            6, "TPassword", "Garder un mot de passe sans le garder : sel + empreinte lente exprès.",
            "PBKDF2-HMAC-SHA-256", TLevel::SOLID,
            "TPassword::hash(pwd) ; TPassword::verify(pwd, stored)",
            {
                { "Peu de mémoire : les cartes graphiques testent beaucoup de mots de passe en parallèle.", "TArgon2" },
                { "Un mot de passe faible reste faible : aucun outil ne remplace un bon mot de passe.", none },
            },
        },
        {
            7, "TCipher", "Chiffrer et authentifier : cacher le texte et détecter toute modification.",
            "ChaCha20-Poly1305 (nonce neuf à chaque écriture)", TLevel::SOLID,
            "TextField content = TextField().secure(TCipher()); TCipher::encrypt(\"…\")",
            {
                { "Une seule clé pour toutes les apps : qui a la clé lit tout.", "TBox" },
                { "Pas de filtre eq sur le champ chiffré.", "TBlindIndex" },
                { "Les TFeature ne chiffrent pas encore tout seuls : appeler seal/open.", "TSecureFeature" },
            },
        },
        {
            8, "TKeyExchange", "Deux nœuds fabriquent le même secret sans jamais l'envoyer.",
            "X25519", TLevel::SOLID,
            "TKeyExchange::shared(myPrivate, theirPublic)",
            {
                { "Rien ne prouve à qui appartient la clé publique reçue (homme du milieu).", "TSign" },
                { "Donne un secret, pas un message chiffré.", "TBox" },
            },
        },
        {
            9, "TSign", "Prouver l'auteur et l'intégrité devant n'importe qui.",
            "Ed25519", TLevel::SOLID,
            "TSign::sign(\"texte\", privateKey) ; TSign::verify(\"texte\", sig, publicKey)",
            {
                { "Ne cache rien : le texte reste lisible.", "TBox" },
                { "Clé privée volée = signatures falsifiées.", "TKeyStore" },
            },
        },
        {
            10, "TBox", "Écrire à un nœud du graphe : chiffré, authentifié et signé par l'émetteur.",
            "X25519 éphémère + ChaCha20-Poly1305 + Ed25519", TLevel::SOLID,
            "TextField content = TextField().secure(TBox()); m.content = secure(\"…\", user2);",
            {
                { "Pas de confidentialité persistante : la clé privée volée plus tard ouvre les anciens messages.", "TRatchet" },
                { "Les clés des nœuds ne vivent qu'en mémoire.", "TKeyStore" },
                { "Pas de filtre eq sur le champ chiffré.", "TBlindIndex" },
            },
        },
        {
            11, "TBlindIndex", "Filtrer en eq sur une valeur chiffrée sans la révéler.",
            "HMAC-SHA-256 de la valeur, clé dérivée de la clé de l'app", TLevel::SOLID,
            "u.emailIndex = TBlindIndex::of(email); filter(u.emailIndex == TBlindIndex::of(x))",
            {
                { "Révèle quelles lignes ont la même valeur (compromis assumé).", none },
                { "Égalité seulement : pas de tri, pas de recherche partielle.", none },
            },
        },
        {
            12, "TKeyStore", "Sauvegarder les clés privées des nœuds, protégées par un mot de passe.",
            "PBKDF2 + ChaCha20-Poly1305", TLevel::SOLID,
            "TKeyStore::exportKeys(pwd) ; TKeyStore::importKeys(blob, pwd)",
            {
                { "Mot de passe perdu = clés perdues (voulu : personne d'autre ne peut les ouvrir).", none },
                { "Le fichier volé peut être attaqué hors ligne, mot de passe par mot de passe.", "TArgon2" },
                { "Les clés passent par la mémoire de l'app, pas par une puce sécurisée.", "TKeychain" },
            },
        },
        { 13, "TArgon2", "Mots de passe résistants aux cartes graphiques (beaucoup de mémoire par essai).", "Argon2id", TLevel::SOLID, "à venir", {}, true },
        { 14, "TSecureFeature", "TFeature qui chiffrent et déchiffrent seules les données en transit.", "TCipher / TBox dans le transport TFeature", TLevel::SOLID, "à venir", {}, true },
        { 15, "TRatchet", "Confidentialité persistante : une clé neuve par message (comme Signal).", "Double Ratchet", TLevel::SOLID, "à venir", {}, true },
        { 16, "TKeychain", "Clés gardées par la puce sécurisée du téléphone ou de l'ordinateur.", "Android Keystore, iOS Keychain, WebCrypto", TLevel::SOLID, "à venir", {}, true },
    };
    return *tools;
}

std::string TSecurityTools::nameOf(const TSecure& tool) {
    if (dynamic_cast<const TSymmetric*>(&tool)) return "TSymmetric";
    if (dynamic_cast<const TAsymmetric*>(&tool)) return "TAsymmetric";
    if (dynamic_cast<const THybrid*>(&tool)) return "THybrid";
    if (dynamic_cast<const TCipher*>(&tool)) return "TCipher";
    return dynamic_cast<const TBox*>(&tool) ? "TBox" : "TSecure";
}

const TToolInfo* TSecurityTools::info(const std::string& tool) {
    for (const TToolInfo& one : all()) if (one.name == tool) return &one;
    return nullptr;
}

std::vector<TToolInfo> TSecurityTools::next(const std::string& tool) {
    std::vector<TToolInfo> r;
    if (const TToolInfo* mine = info(tool)) for (const std::string& name : mine->next()) if (const TToolInfo* one = info(name)) r.push_back(*one);
    return r;
}

std::string TSecurityTools::lesson(const std::string& tool) {
    const TToolInfo* t = info(tool);
    if (!t) return "Outil inconnu : " + tool;
    std::string r = std::to_string(t->rank) + ". " + t->name;
    if (t->level == TLevel::STUDY) r += " (étude : jamais en production)";
    if (t->planned) r += " (prévu)";
    r += "\nBut : " + t->purpose + "\nAlgorithme : " + t->algorithm + "\nUsage : " + t->usage;
    if (!t->limits.empty()) r += "\nLimites :";
    for (const TLimit& l : t->limits) r += "\n - " + l.problem + (l.solvedBy ? " -> prends " + *l.solvedBy : std::string(" (compromis assumé)"));
    return r;
}

const std::vector<TToolInfo>& TSecurity::tools() { return TSecurityTools::all(); }
std::string TSecurity::lesson(const std::string& tool) { return TSecurityTools::lesson(tool); }
std::string TSecurity::lesson(const TSecure& tool) { return TSecurityTools::lesson(tool); }

} // namespace ai::tambo::tmodeler
