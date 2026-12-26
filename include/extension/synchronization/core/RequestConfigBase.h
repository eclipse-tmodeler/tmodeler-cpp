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

#include <memory>
#include <optional>
#include <string>

namespace ai::tambo::tmodeler {

class TFeatureGb;
class TFlowGb;

/** Ce qui accompagne une demande au serveur : la requête, et le flux ou la fonctionnalité qui attend la réponse. */
class RequestConfigBase {
public:
    explicit RequestConfigBase(bool pull = false, std::optional<std::string> cmd = std::nullopt) : pull(pull), cmd(std::move(cmd)) {}
    virtual ~RequestConfigBase() = default;
    bool isFlow() const { return flow != nullptr; }
    bool isFeature() const { return feature != nullptr; }

    bool pull;
    std::optional<std::string> cmd, loadTimer;
    std::shared_ptr<TFlowGb> flow;
    std::shared_ptr<TFeatureGb> feature;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::RequestConfigBase;
}
