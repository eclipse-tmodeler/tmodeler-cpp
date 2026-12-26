/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "Models.h"

#include <stdexcept>

#include "Session.h"

namespace samples {

TM_MANAGER(Author) TM_MANAGER(Tag) TM_MANAGER(Book) TM_MANAGER(Note)
TM_MANAGER(Clinic) TM_MANAGER(Room) TM_MANAGER(Branch) TM_MANAGER(Locker) TM_MANAGER(Safe) TM_MANAGER(SecretNote) TM_MANAGER(Wallet)
TM_MANAGER(Shelf) TM_MANAGER(Loan) TM_MANAGER(GoMedia) TM_MANAGER(ChatMedia)

Tms<Visit> Visit::tms = Tms<Visit>()
    .check([](auto& v) { return v.end > v.start; })
    .check("salle nommée", [](auto& v) {
        if (!v.room.available()) throw std::logic_error("pas de salle");            // plante si la visite n'a pas de salle
        return !v.room->name.isNull();
    });

Tms<Jar> Jar::tms = Tms<Jar>().unique([](auto& j) { return j.label && j.shelf; });

} // namespace samples
