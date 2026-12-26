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
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "db/TtableLink.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

/**
 * Ce que la suppression de quelques objets entraîne ailleurs, selon le `onDelete` des liens qui les citent :
 * CASCADE supprime aussi, SET NULL et SET DEFAULT vident le lien, RESTRICT refuse ; sans `onDelete`, rien.
 *
 * TModeler s'en charge lui-même : un lien est un id du serveur, ou la clé locale en négatif, et aucune base ne le devine.
 */
class TdataCascade {
public:
    /**
     * Suit les liens, sans rien écrire. Rien si aucun ne cite ce modèle.
     * [fromServer] : supprimé pour de vrai ; sinon c'est l'application qui le demande, et un objet qui est aussi sur le serveur est seulement marqué.
     */
    static std::unique_ptr<TdataCascade> follow(const TmsGb& tms, const TmsGb::Items& items, bool fromServer);
    /** RESTRICT : une ligne encore là cite un objet à supprimer. Une suppression venue du serveur est faite quand même : il a déjà décidé. */
    void allowed(const std::string& model) const;
    /** Écrit tout, sauf la suppression des objets de départ. */
    void execute();

private:
    struct Row { std::int64_t key, id, state; };                    // 0 : absent
    /** Des lignes d'une même table, atteintes par [link] ; les premières, celles qu'on demande de supprimer, par aucun. */
    struct Part { std::shared_ptr<Tdb> db; std::string table; std::optional<TtableLink> link; std::vector<Row> rows; };
    using Base = std::pair<std::shared_ptr<Tdb>, std::vector<TtableLink>>;

    void follow(Part root);
    static std::vector<Row> citing(const Part& part, const KeysType& cited);
    KeysType staying(const Part& part) const;
    static std::string name(const std::string& table);

    std::vector<Base> _bases;
    bool _fromServer = false;
    std::vector<Part> _gone;                                        // à supprimer
    std::vector<Part> _marked;                                      // aussi sur le serveur : à marquer, il confirmera
    std::vector<Part> _emptied;                                     // lien à vider
    std::vector<Part> _blocking;
    std::map<std::pair<const Tdb*, std::string>, std::set<std::int64_t>> _seen;
};

} // namespace ai::tambo::tmodeler
