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

#include <vector>

namespace ai::tambo::tmodeler {

class TBaseModel;

/** Annonce qu'un objet a changé en mémoire, sans l'enregistrer. Ceux qui l'attendent se sont abonnés par `x.onEmit(…)` ou `x.onChange(…)`. */
struct TmEventBus {
    static void publish(TBaseModel& item);
    static void publish(const std::vector<TBaseModel*>& items) { for (TBaseModel* one : items) publish(*one); }
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::model {
    using ::ai::tambo::tmodeler::TmEventBus;
}
