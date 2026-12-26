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
#include <optional>

#include "../core/Tany.h"

namespace ai::tambo::tmodeler {

class RequestConfigBase;
class TBaseModel;

/** Ce que rend un envoi au serveur : les ids concernés ; rien si l'envoi a échoué. */
using ResultCallback = std::function<void(const std::optional<KeysType>& ids)>;

/** Prévenu quand les objets d'un modèle changent, et quand il faut les envoyer au serveur. */
class TModelObserver {
public:
    virtual ~TModelObserver() = default;
    virtual void onModelChange(KeysType& keys) = 0;
    virtual void onSave(KeysType& keys) = 0;
    virtual void onCreate(KeysType& keys) = 0;
    virtual void onUpdate(KeysType& keys) = 0;
    virtual void onDelete(KeysType& keys) = 0;
    /** Cet objet a changé en mémoire, sans être enregistré (`x.emit(…)`). */
    virtual void onEmit(TBaseModel& /*item*/) {}

    // Seule la synchronisation (TBridge) les écoute.
    virtual void onServeCreate(KeysType& /*ids*/, const ResultCallback& /*res*/, const std::shared_ptr<RequestConfigBase>& /*config*/) {}
    virtual void onServeUpdate(KeysType& /*ids*/, const ResultCallback& /*res*/, const std::shared_ptr<RequestConfigBase>& /*config*/) {}
    virtual void onServeDelete(KeysType& /*ids*/, const ResultCallback& /*res*/, const std::shared_ptr<RequestConfigBase>& /*config*/) {}
    virtual void onServeRefresh(KeysType& /*ids*/, const ResultCallback& /*res*/, const std::shared_ptr<RequestConfigBase>& /*config*/) {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::KeysType;
    using ::ai::tambo::tmodeler::ResultCallback;
    using ::ai::tambo::tmodeler::TModelObserver;
}
