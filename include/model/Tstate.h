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

#include "../field/advanced/TimeField.h"
#include "../field/common/IntField.h"
#include "TModel0.h"

namespace ai::tambo::tmodeler {

/** L'état d'un objet : quand il a été créé, modifié, envoyé, supprimé… `_state` est celui de l'appareil, `state` celui du serveur. */
class Tstate : public TModel0<Tstate> {
    TM_SCHEMA_EXPLICIT(TMSuper(TModel0), Tstate, "ai.tambo.tmodeler.model",
        TF(created), TF(uploaded), TF(permission), TF(granted), TF(denied), TF(loaded), TF(started), TF(ended), TF(canceled), TF(stopped), TF(enabled), TF(disabled),
        TF(connected), TF(disconnected), TF(updated), TF(done), TF(deleted), TF(response), TF(sent), TF(received), TF(read), TF(status))
    TimeField created, uploaded, permission, granted, denied, loaded, started, ended, canceled, stopped, enabled, disabled,
        connected, disconnected, updated, done, deleted, response, sent, received, read;
    IntField status;

    struct Status {
        static constexpr int CREATED = 0, UPLOADED = 1, PERMISSION = 2, GRANTED = 3, DENIED = 4, LOADED = 5, STARTED = 6, ENDED = 7, CANCELED = 8, STOPPED = 9,
            ENABLED = 10, DISABLED = 11, CONNECTED = 12, DISCONNECTED = 13, UPDATED = 14, DONE = 15, DELETED = 16, RESPONSE = 17;
    };
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::Tstate;
}
