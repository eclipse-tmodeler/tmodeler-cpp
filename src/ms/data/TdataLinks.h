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

#include <memory>
#include <string>
#include <vector>
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

/**
 * Qui cite qui : noté sur chaque objet cité (`linkers`), avec le modèle, le champ et la clé de celui qui le cite.
 * Quand le serveur lui donne son id, ceux qui le citent encore par sa clé locale sont ainsi retrouvés (`notifyLinks`).
 */
struct TdataLinks {
    struct Link { const TBaseModel* owner; const std::string* field; };
    /** Un objet cité : les copies qu'on en a en main, et ceux qui le citent. */
    struct Cited {
        std::vector<std::shared_ptr<TBaseModel>> copies;
        std::vector<Link> links;
    };

    /** Les objets que vont citer ceux-ci. Un lien suit son objet : il prend la clé que celui-ci a maintenant, et il faut qu'il soit enregistré. */
    static std::vector<Cited> cited(const TmsGb::Items& owners);
    /**
     * Note ces liens, dont les propriétaires viennent d'être écrits et sont tous du même modèle ; [updated] : ceux qui l'étaient déjà.
     * Seule la colonne `linkers` de chaque objet cité est récrite, une fois, à partir de ce que la base en sait.
     */
    static void note(const std::vector<Cited>& all, const TmsGb::Items& updated);
};

} // namespace ai::tambo::tmodeler
