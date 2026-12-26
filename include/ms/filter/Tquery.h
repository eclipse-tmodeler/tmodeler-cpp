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

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "TFilterBuilder.h"

namespace ai::tambo::tmodeler {

class BaseField;
class TBaseModel;
class TFeatureGb;
class TFlowGb;
class Tattr;
class TobGb;

/** Une requête en cours d'écriture : ses variables, ce qu'on lui a déjà demandé, et comment la lire. Partagée par toute la chaîne d'appels. */
struct Tquery {
    TFilterBuilder builder;
    /** Ses variables, une par modèle : `with(o, c)`. */
    std::vector<TBaseModel*> items;
    /** Celles que TModeler a créées lui-même, pour une lambda. */
    std::vector<std::shared_ptr<TBaseModel>> owned;
    /** Le nom de la table de chaque variable, dans la requête. */
    std::vector<std::string> names;
    JoinType join = JoinType::INNER;
    /** N'est lue qu'à `build()`. */
    bool lazy = false;
    bool deepLink = true;
    /** À qui rendre les objets que le serveur enverra. */
    std::shared_ptr<TFlowGb> flow;
    std::shared_ptr<TFeatureGb> feature;

    // ------------------------------------------------------------ de quelle variable parle un champ
    /** La variable qui porte ce champ, ou qui est cet objet ; -1 : aucune. Seule l'adresse est regardée. */
    int owner(const BaseField* f) const;
    int owner(const TobGb* item) const;
    /** Les variables dont parle cette condition. */
    std::vector<int> cited(const Tx& tx) const;
    /** Appelé pour un champ qui n'est à aucune variable : rend sa colonne, ou refuse. */
    using Stray = std::function<std::string(const Tattr* field)>;
    /** `t0.total` ; [attr] : ce champ, tel que sa classe le décrit. */
    std::string column(const BaseField* f, const Tattr* attr, const Stray& stray) const;
    /**
     * La même condition, dont chaque champ est devenu une colonne de la requête. [server] : pour le serveur, dont les tables n'ont
     * que des ids ; [added] : la variable dont la table arrive avec elle.
     */
    Tx placed(const Tx& tx, const Stray& stray, bool server = false, int added = -1) const;
};

} // namespace ai::tambo::tmodeler
