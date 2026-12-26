/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "Modeles.h"

namespace communs {

TM_MANAGER(Customer) TM_MANAGER(Product) TM_MANAGER(Order) TM_MANAGER(Basket) TM_MANAGER(Contact) TM_MANAGER(Letter) TM_MANAGER(Room) TM_MANAGER(Post)
TM_MANAGER(Poet) TM_MANAGER(Theme) TM_MANAGER(Poem) TM_MANAGER(Shop) TM_MANAGER(Ticket) TM_MANAGER(Coupon) TM_MANAGER(Owner) TM_MANAGER(Pet)
TM_MANAGER(First) TM_MANAGER(Second) TM_MANAGER(OldTable) TM_MANAGER(Priced) TM_MANAGER(Ruled) TM_MANAGER(Indexed) TM_MANAGER(Quoted) TM_MANAGER(Grown)
TM_MANAGER(Memo) TM_MANAGER(Tag) TM_MANAGER(Sheet) TM_MANAGER(Agency) TM_MANAGER(Airport) TM_MANAGER(Named) TM_MANAGER(Person) TM_MANAGER(Badge)
TM_MANAGER(Company) TM_MANAGER(Team) TM_MANAGER(Member) TM_MANAGER(Service) TM_MANAGER(Worker) TM_MANAGER(Contract) TM_MANAGER(Lease)

Tms<Offer> Offer::tms = Tms<Offer>().check([](auto& o) { return o.end > o.start; });
Tms<Employee> Employee::tms = Tms<Employee>().unique([](auto& e) { return e.name && e.city; });

} // namespace communs
