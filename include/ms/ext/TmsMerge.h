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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include "../../scheduler/StepSpec.h"
#include "../TmsGb.h"

namespace ai::tambo::tmodeler {

class Trow;

/** Une demande qui n'a pas de réponse. */
[[noreturn]] void refuse(const std::string& why);

/** Un modèle d'une fusion : sa variable, et ce que demande son bloc. */
struct TmergeStep {
    explicit TmergeStep(const TmsGb& tms, bool resolve = false);

    TmsGb tms;
    /** Une variable neuve à chaque fusion : le même modèle peut y être deux fois. */
    std::shared_ptr<TBaseModel> item;
    /** Faut-il suivre les liens des objets lus ? */
    bool resolve;
    StepSpec spec;
    Tx filter;

    /** Quelques objets seulement de ce modèle pour chaque ligne : « le dernier de chaque ». */
    bool picks() const { return spec.size > 0 || spec.skip > 0; }
    /** Pour départager deux objets à égalité : le sens du tri de l'étape ; sans tri, le plus récent d'abord si l'étape n'en garde que quelques-uns. */
    Top tie() const;
};

/** La requête d'une fusion ; ses tables y sont nommées `t0`, `t1`… Une demande impossible est une erreur qui nomme les champs, jamais une liste vide. */
class Tmerge {
public:
    explicit Tmerge(std::vector<TmergeStep> all);

    /**
     * Lit les lignes ; [fresh] dit où ranger les objets de chacune, un par étape : un objet absent y est marqué `isNull()`.
     * [count] : au plus tant de lignes (0 : toutes), après en avoir passé [skip]. [latest] : la plus récente d'abord, si aucun tri
     * n'est demandé. [only] : seulement les lignes où la première étape a cette clé (0 : toutes).
     */
    void rows(int count, int skip, const TmsGb::Fresh& fresh, bool latest = false, std::int64_t only = 0);

    struct Row { Tany group, value; };
    /**
     * Des valeurs au lieu d'objets : [value] pour chaque valeur de [group], dans l'ordre que demande la première étape ; sans groupe,
     * une seule fois, pour tout. Pour un lien, le groupe est la clé locale de l'objet cité. [present] : sans les lignes qui n'en ont pas.
     */
    std::vector<Row> values(const std::optional<Tcite>& group, const std::optional<Tx>& value, bool present = false);

    /** `Order.total` : ce champ, dans un message. */
    std::string label(const Tcite& f) const;
    /** `t0.total` : sa colonne ; refuse un champ qui n'est à aucune variable. */
    std::string key(const Tcite& f) const;
    /** Pour continuer la requête : `filter`, `order`, `sub`. */
    const std::shared_ptr<Tquery>& query() const { return _q; }

private:
    /** Le lien entre la table ajoutée et la table [other], déjà là. [inside] : c'est la table ajoutée qui le porte. */
    struct Link { Tcite by; int other; bool inside; };

    void enter(TmergeStep step);
    std::vector<int> tables();
    bool add(int i, const Link& link);
    Link link(int i);
    std::vector<Tcite> between(int a, int b) const;
    std::string list(int a, int b) const;
    Tcite target(const Tcite& f);
    void choose();
    void page(int count, int skip);
    void sort(const std::vector<Tx>& all);
    Tx placed(const Tx& tx) const;
    const Tclass& classOf(int i) const { return *_steps[static_cast<std::size_t>(i)].tms.modelClass(); }
    std::string name(int i) const;
    void ask(const std::string& sql, const std::function<void(const Trow&)>& each) const;

    std::vector<TmergeStep> _steps;
    std::vector<Tcite> _asked;
    std::shared_ptr<Tquery> _q;
};

namespace detail {

/** Aucun bloc : rien de plus à demander. */
struct Nothing { template <class... A> void operator()(A&...) const {} };

/** Appelle le bloc d'une demande, avec ses réglages en premier s'il les prend : `[](auto& s, auto& o) { … }` ou `[](auto& o) { … }`. */
template <class F, class S, class... A>
decltype(auto) tell(const F& ask, S& spec, A&... items) {
    if constexpr (std::is_invocable_v<const F&, S&, A&...>) return ask(spec, items...);
    else {
        static_assert(std::is_invocable_v<const F&, A&...>, "TModeler : ce bloc recoit une variable par modele, et avant elles les reglages (s) s'il en a besoin");
        return ask(items...);
    }
}

/** Le filtre que rend ce bloc ; aucun s'il ne rend rien, ou `nullptr`. */
template <class F, class S, class... A>
Tx filterOf(const F& ask, S& spec, A&... items) {
    using R = std::decay_t<decltype(tell(ask, spec, items...))>;
    if constexpr (std::is_void_v<R> || std::is_null_pointer_v<R>) { tell(ask, spec, items...); return Tx(); }
    else return tell(ask, spec, items...);
}

} // namespace detail

} // namespace ai::tambo::tmodeler
