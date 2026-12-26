/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/filter/Tquery.h"

#include <algorithm>

#include "core/Tclass.h"
#include "field/base/BaseField.h"
#include "model/TBaseModel.h"

namespace ai::tambo::tmodeler {

namespace {

/** Où est ce champ, compté depuis le début de l'objet. */
std::ptrdiff_t placeIn(const TobGb& o, const BaseField* f) { return reinterpret_cast<const char*>(f) - reinterpret_cast<const char*>(&o); }

/** `(t.customer = c.id OR t.customer = -c._id)` : [link] cite l'objet de la table [to]. */
std::string linkText(const std::string& link, const std::string& to, bool server, bool added) {
    if (server) return link + " = " + to + ".id";
    // La colonne de la table ajoutée reste seule de son côté : la base passe alors par son index.
    if (added) return "(" + to + ".id = " + link + " OR " + to + "._id = -" + link + ")";
    return "(" + link + " = " + to + ".id OR " + link + " = -" + to + "._id)";
}

} // namespace

int Tquery::owner(const BaseField* f) const {
    for (std::size_t i = 0; f && i < items.size(); i++) if (items[i]->clazz().at(placeIn(*items[i], f))) return static_cast<int>(i);
    return -1;
}

int Tquery::owner(const TobGb* item) const {
    for (std::size_t i = 0; item && i < items.size(); i++) if (static_cast<const TobGb*>(items[i]) == item) return static_cast<int>(i);
    return -1;
}

std::vector<int> Tquery::cited(const Tx& tx) const {
    std::vector<int> all;
    const auto add = [&](int i) { if (i >= 0 && std::find(all.begin(), all.end(), i) == all.end()) all.push_back(i); };
    const std::function<void(const Tx&)> visit = [&](const Tx& x) {
        add(owner(x.field));
        add(owner(x.other));
        add(owner(x.item));
        if (x.v1) visit(*x.v1);
        if (x.v2) visit(*x.v2);
    };
    visit(tx);
    return all;
}

std::string Tquery::column(const BaseField* f, const Tattr* attr, const Stray& stray) const {
    const int i = owner(f);
    if (i < 0) return stray(attr);
    const TobGb& o = *items[static_cast<std::size_t>(i)];
    return names[static_cast<std::size_t>(i)] + "." + o.clazz().at(placeIn(o, f))->name;
}

Tx Tquery::placed(const Tx& tx, const Stray& stray, bool server, int added) const {
    return tx.map([&](Tx& x) {
        if (!x.field) return;
        std::string key = column(x.field, x.attr, stray);
        const int to = owner(x.item);
        if (to >= 0) {
            x = Tx();
            x.fieldKey = linkText(key, names[static_cast<std::size_t>(to)], server, to == added);
            return;
        }
        x.fieldKey = std::move(key);
        if (owner(x.other) >= 0) x.valueKey = column(x.other, nullptr, stray);
    });
}

} // namespace ai::tambo::tmodeler
