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

#include "../field/advanced/ListField.h"
#include "../field/advanced/ModelField.h"
#include "TBaseModel.h"
#include "Tlinker.h"
#include "Tstate.h"

namespace ai::tambo::tmodeler {

/** Ce que tout modèle a en plus de ses propres champs, sans connaître son type : son état, et ceux qui le citent. */
class TModelGb : public TBaseModel {
    TM_SCHEMA_BASE(TMSuper(TBaseModel), TModelGb, "", TF(state), TF(_state), TF(linkers))
    /** Son état au serveur, reçu avec l'objet ; et sur cet appareil. */
    ModelField<Tstate> state = ModelField<Tstate>().onDelete(TF::CASCADE);
    ModelField<Tstate> _state = ModelField<Tstate>().onDelete(TF::CASCADE);
    /** Qui cite cet objet. Jamais lus avec lui, des milliers d'objets peuvent le citer : seulement quand on les demande. */
    ListField<Tlinker> linkers = ListField<Tlinker>().onDelete(TF::CASCADE).onDemand();

    int create() override { return save(); }
    int update() override { return save(); }
    /** Le range parmi les objets arrêtés : il existe toujours, `exists()` est faux. */
    void stop() override;
    bool onUpdate() const override;
    bool onDelete() const override { return isServed() && onActionDelete(); }
    bool onActionDelete() const override;
    bool onStopped() const override;
    void applyUpload() override;
    bool autoServe() const override;

    /** Un autre objet le cite par ce champ. */
    bool contentLink(const TBaseModel& t, const std::string& field) const;
    /** Récrit son lien dans tous ceux qui le citent : ils le citaient par sa clé locale, ils le citent alors par l'id du serveur. */
    void notifyLinks();

    void initStates() override;
    ProcessType saveX(bool fromServer, bool manualServe = false) override;
    ProcessType deleteX(bool fromServer, bool manualServe = false) override;

protected:
    /** `_state`, lu dans la base au besoin, même si les liens de cet objet ne sont pas suivis ; `nullptr` s'il n'en a pas. */
    std::shared_ptr<Tstate> liveState() const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TModelGb;
}
