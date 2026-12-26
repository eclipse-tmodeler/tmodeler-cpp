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

#include "../field/advanced/BoolField.h"                    // de quoi écrire un modèle, quels que soient ses champs
#include "../field/advanced/EnumField.h"
#include "../field/advanced/EnumsField.h"
#include "../field/advanced/JsonField.h"
#include "../field/advanced/ListField.h"
#include "../field/advanced/ModelField.h"
#include "../field/advanced/TimeField.h"
#include "../field/common/FloatField.h"
#include "../field/common/IntField.h"
#include "../field/common/TextField.h"
#include "TModelGb.h"

namespace ai::tambo::tmodeler {

/**
 * Un modèle : une classe dont les objets vivent dans une base, et au serveur si on le demande.
 *
 *     class Product : public TModel<Product> {
 *         TM_SCHEMA(Product, "models.shops", TF(name), TF(price))
 *         TextField name = TextField().notNull();
 *         FloatField price;
 *     };
 *     TM_MANAGER(Product)                         // une seule fois, dans un fichier .cpp
 *
 *     Product p;
 *     p.name = "Riz";
 *     p.save();
 */
template <class T>
class TModel : public TModelOf<T, TModelGb> {
public:
    using TModelGb::del;
    /** Le supprime au serveur ; [result] reçoit sa réponse. */
    T& serveDelete(std::function<void(const T*)> result = nullptr) { this->gb().serveDelete({ this->_id.get() }, this->one(std::move(result))); return this->me(); }
    template <class F, std::enable_if_t<std::is_invocable_v<F&, const T*>, int> = 0>
    T& del(F&& result) { return serveDelete(std::forward<F>(result)); }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TModel;
}
