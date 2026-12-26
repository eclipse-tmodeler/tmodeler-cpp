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

namespace ai::tambo::tmodeler {

class TApp;

/** Les fonctionnalités partagent la bande passante par application ([TBand]), sans verrou commun à toutes. */
class FeatureLock {
public:
    using Done = std::function<void()>;
    /**
     * Prend une place pour [app], puis lance [block]. La place est rendue quand il appelle `done`, ou quand plus rien ne peut l'appeler.
     * Un moteur de synchronisation qui gère lui-même ses demandes (`concurrencyReadWrite`) n'attend aucune place.
     */
    static void controlled(const TApp* app, std::function<void(const Done& done)> block);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::FeatureLock;
}
