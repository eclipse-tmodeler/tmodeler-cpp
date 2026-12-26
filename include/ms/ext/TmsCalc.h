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
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>

#include "../../core/Ttime.h"
#include "../../field/advanced/EnumField.h"
#include "../../field/advanced/ListFieldGb.h"
#include "../../field/advanced/ModelFieldGb.h"
#include "TmsMerge.h"

namespace ai::tambo::tmodeler {

/**
 * Ce que reçoit le bloc de `calc` et de `distinct` avant les variables, s'il le demande : [filter], et les réglages de [StepSpec] :
 * `group` (un calcul par valeur de ce champ), `order` (aussi par un calcul : `-o.total.sum()`), `size` et `skip` (combien de
 * groupes), `on` (le lien à prendre, dans une fusion).
 */
struct CalcSpec : StepSpec {
    /** Les lignes à prendre ; si c'est un calcul (`o.total.sum() > 45.0`), les groupes à garder. */
    Tx filter;
};

namespace detail {

/** Une ligne de calcul, telle que la base l'a rendue. */
struct CalcRow {
    Tany group, value;
    /** Le champ qui a servi de groupe, tel que sa classe le décrit ; l'objet cité, si c'est un lien. */
    const BaseField* by = nullptr;
    std::shared_ptr<TBaseModel> item;
};

/** [origin] : le champ de la variable dont [asked] est la copie. */
std::vector<CalcRow> calculated(std::vector<TmergeStep> steps, const CalcSpec& spec, const BaseField& asked, const BaseField* origin);
std::vector<CalcRow> differing(std::vector<TmergeStep> steps, const CalcSpec& spec, const BaseField& asked, const BaseField* origin);
std::int64_t counted(std::vector<TmergeStep> steps);

/** La valeur d'une colonne, comme la lit ce champ ; un lien et une liste n'en ont pas. */
template <class F>
std::optional<typename F::Value> valueIn(const F& field, const Tany& cell) {
    if constexpr (!std::is_base_of_v<ModelFieldGb, F> && !std::is_base_of_v<ListFieldGb, F>) if (!absent(cell)) return field.fromColumn(cell);
    return std::nullopt;
}

/** La même, quand on ne connaît que son type. */
template <class G>
std::optional<G> valueAs(const BaseField* by, const Tany& cell) {
    if (absent(cell)) return std::nullopt;
    if constexpr (std::is_enum_v<G>) {
        const auto* own = dynamic_cast<const EnumField<G>*>(by);
        return (own ? own->codes() : Tenum<G>::of()).find(cellText(cell));
    }
    else if constexpr (std::is_same_v<G, LocalDateTime>) {
        LocalDateTime t;
        return LocalDateTime::parse(cellText(cell), t) ? std::optional<G>(t) : std::nullopt;
    }
    else return valueOf<G>(cell);
}

} // namespace detail

/**
 * Ce que rend `calc` : une ligne par groupe, dans l'ordre demandé ; une seule s'il n'y a pas de groupe.
 *
 *     for (auto& row : Order::tms.calc([](auto& s, auto& o) { s.group = o.customer; return o.total.sum(); }))
 *         std::cout << row.template group<Customer>().name.get() << " : " << row.value.value_or(0) << "\n";
 */
template <class V>
class Tcalc {
public:
    /** Une ligne ; [value] : son calcul, absent s'il n'y avait rien à calculer. */
    struct Row {
        std::optional<V> value;

        /**
         * La valeur du champ de `group` : `row.group<std::string>()`, absente quand les lignes n'en avaient pas. Pour un lien,
         * l'objet lui-même, vide (`isNull()`) quand il n'y en a pas : `row.group<Customer>().name`.
         */
        template <class G>
        auto group() const {
            if constexpr (std::is_base_of_v<TBaseModel, G>) {
                if (const auto* known = dynamic_cast<const G*>(raw.item.get())) return G(*known);
                G none;
                none.null(true);
                return none;
            }
            else return detail::valueAs<G>(raw.by, raw.group);
        }
        /** Ses lignes avaient une valeur. */
        bool grouped() const { return raw.item || !absent(raw.group); }

        detail::CalcRow raw;
    };

    Tcalc() = default;
    explicit Tcalc(std::vector<Row> rows) : _rows(std::move(rows)) {}

    /** Le calcul de la première ligne : celui de tout le modèle quand il n'y a pas de groupe. */
    std::optional<V> value() const { return _rows.empty() ? std::nullopt : _rows.front().value; }
    const std::vector<Row>& rows() const { return _rows; }
    std::size_t size() const { return _rows.size(); }
    bool empty() const { return _rows.empty(); }
    const Row& operator[](std::size_t i) const { return _rows[i]; }
    auto begin() const { return _rows.begin(); }
    auto end() const { return _rows.end(); }

private:
    std::vector<Row> _rows;
};

} // namespace ai::tambo::tmodeler
