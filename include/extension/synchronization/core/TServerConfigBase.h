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

#include <any>
#include <optional>
#include <string>

namespace ai::tambo::tmodeler {

class TmsGb;

/** L'adresse d'un modèle ou d'une base sur le serveur. Sans moteur de synchronisation, elle n'en a pas. */
class TServerConfigBase {
public:
    virtual ~TServerConfigBase() = default;
    /** Le nom du modèle sur le serveur ; rien sans synchronisation. */
    virtual std::optional<std::string> getModelName() const { return std::nullopt; }
    virtual bool isConfig() const { return false; }
    virtual TServerConfigBase& with(const std::string& /*link*/) { return *this; }
    virtual TServerConfigBase& with(const std::string& /*model*/, const std::string& /*modelHost*/, const std::string& /*mediaHost*/, const std::any& /*syncListener*/ = {}) { return *this; }
    virtual TServerConfigBase& with(const TmsGb& /*tms*/) { return *this; }

    /** Tout objet enregistré part aussi au serveur. */
    bool autoSync = false;
    bool supportsSpatial = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::TServerConfigBase;
}
