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

#include "../core/Tserial.h"

namespace ai::tambo::tmodeler {

/** La façon ordinaire d'écrire un modèle en JSON ; on en dérive pour la changer (`TM_SERIAL(MonSerial())`). */
class TmSerial : public Tserial {};
/** Son nom avant l'alignement sur Kotlin. */
using TMserial = TmSerial;

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TmSerial;
    using ::ai::tambo::tmodeler::TMserial;
}
