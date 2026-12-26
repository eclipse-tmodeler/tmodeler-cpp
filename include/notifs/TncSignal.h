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
#include "../field/advanced/JsonField.h"
#include "../field/common/TextField.h"
#include "../model/TModel0.h"
#include "../ms/Tms.h"

namespace ai::tambo::tmodeler {

/** Un signal ([TncSignal]) sans son type : ses champs, et ce qu'on peut lui demander. */
class TncSignalGb : public TBaseModel {
    TM_SCHEMA_BASE(TMSuper(TBaseModel), TncSignalGb, "", TF(_model), TF(items), TF(title), TF(message), TF(extraData))

    /** Le nom du modèle visé, tel que TModeler le connaît (`Message::tms.name()`). */
    TextField _model;
    JsonField items = JsonField().resetAsArray();
    TextField title, message;
    JsonField extraData;

    /** Vrai si le signal concerne ce modèle ; une sous-classe peut affiner (le nom sur le serveur…). */
    virtual bool of(const TmsGb& tms) const { return _model.get() == tms.name(); }
    bool containsKeys() const { return !items.asList<std::int64_t>().empty(); }
    /** Il ne porte que des ids : les données sont à rechercher. */
    bool isSignalOnly() const { return containsKeys(); }
    /** Il porte les données elles-mêmes : rien à rechercher. */
    bool carriesData() const { return !items.empty() && !containsKeys(); }
    /** Les objets de ce modèle que le signal désigne, avec leur seul id ; aucun s'il porte les données. */
    template <class K>
    Tlist<K> itemsOf(const Tms<K>& /*model*/) const {
        Tlist<K> all;
        for (const std::int64_t id : items.asList<std::int64_t>()) {
            all.emplace_back();
            all.back().id = id;
        }
        return all;
    }
    /** Le remplit depuis un JSON ; ce qui est inconnu ou mal écrit ne change rien. */
    void parse2(const std::string& json) { parse(json); }
};

/**
 * Un signal instantané : « tel modèle a changé ». C'est ce que reçoit `Tnc::listen` ; sa forme réelle (champs propres, protocole du
 * serveur) est celle de la sous-classe donnée par le moteur de synchronisation.
 *
 * Deux façons de prévenir vivent ensemble : le signal seul (`items` = des ids, l'application va chercher les données : [isSignalOnly]),
 * et les données embarquées (`items` = les données elles-mêmes : [carriesData]). `TFeature::handleNotification` tranche entre les deux.
 */
template <class T>
class TncSignal : public TModelOf<T, TncSignalGb> {
    TM_SCHEMA_BASE(&(TncSignalGb::clazz()), TncSignal, "")
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::notifs {
    using ::ai::tambo::tmodeler::TncSignal;
    using ::ai::tambo::tmodeler::TncSignalGb;
}
