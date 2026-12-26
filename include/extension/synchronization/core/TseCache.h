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

#include <optional>
#include <string>

namespace ai::tambo::tmodeler {

class TmsGb;

/** L'heure du dernier chargement de chaque modèle ; tenue par le moteur de synchronisation. */
class TseCache {
public:
    virtual ~TseCache() = default;
    virtual std::optional<std::string> getLoadTimer(const TmsGb& /*model*/) { return std::nullopt; }
    virtual void setLoadTimer(const TmsGb& /*model*/, const std::string& /*value*/) {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::TseCache;
}
