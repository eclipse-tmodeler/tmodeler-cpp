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
#include <vector>

namespace ai::tambo::tmodeler {

class TSecure;

/** Le niveau d'un outil : d'étude (pour comprendre, jamais en production), ou solide (algorithme reconnu). */
enum class TLevel { STUDY, SOLID };

/** Une limite d'un outil, et l'outil qui la lève ; rien : compromis assumé, aucun outil ne la lève. */
struct TLimit {
    std::string problem;
    std::optional<std::string> solvedBy;
};

/** La fiche d'un outil. [planned] : annoncé, sa place est fixée, mais il n'est pas encore livré. */
struct TToolInfo {
    int rank = 0;
    std::string name, purpose, algorithm;
    TLevel level = TLevel::SOLID;
    std::string usage;
    std::vector<TLimit> limits;
    bool planned = false;
    /** Les outils qui lèvent ses limites, chacun une fois, dans l'ordre des limites. */
    std::vector<std::string> next() const;
};

/**
 * La boîte à outils de la sécurité : on commence petit, chaque outil montre ses limites et désigne celui qui les lève. Pour l'enseignement :
 *
 *     std::cout << TSecurity::lesson(TSymmetric());        // but, limites, et « prends TCipher »
 *     for (const auto& t : TSecurity::tools()) std::cout << t.rank << ". " << t.name << " : " << t.purpose << "\n";
 */
class TSecurityTools {
public:
    static const std::vector<TToolInfo>& all();
    /** La fiche d'un outil, par son nom ou par l'outil lui-même : `info("THash")`, `info(TBox())` ; `nullptr` s'il n'existe pas. */
    static const TToolInfo* info(const std::string& tool);
    static const TToolInfo* info(const TSecure& tool) { return info(nameOf(tool)); }
    /** Les fiches des outils qui lèvent les limites de celui-ci. */
    static std::vector<TToolInfo> next(const std::string& tool);
    static std::vector<TToolInfo> next(const TSecure& tool) { return next(nameOf(tool)); }
    /** La leçon : but, algorithme, usage, limites et outil à prendre ensuite. */
    static std::string lesson(const std::string& tool);
    static std::string lesson(const TSecure& tool) { return lesson(nameOf(tool)); }

private:
    static std::string nameOf(const TSecure& tool);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::security {
    using ::ai::tambo::tmodeler::TLevel;
    using ::ai::tambo::tmodeler::TLimit;
    using ::ai::tambo::tmodeler::TSecurityTools;
    using ::ai::tambo::tmodeler::TToolInfo;
}
