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
#include <memory>
#include <string>
#include <vector>

namespace ai::tambo::tmodeler {

class TBaseModel;
class TFeatureGb;

/** La partie profonde des fonctionnalités ([TFeature]) : ce qui part au serveur, et ce qui en revient. Inactive sans moteur. */
class TFeatureDeepBase {
public:
    virtual ~TFeatureDeepBase() = default;
    virtual std::string data(TFeatureGb& /*feature*/, const std::vector<TBaseModel*>& /*firstMainInstances*/) { return ""; }
    virtual void handleNotification(TFeatureGb& /*feature*/, TBaseModel& /*notif*/, const std::function<void(bool)>& /*result*/) {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization::core {
    using ::ai::tambo::tmodeler::TFeatureDeepBase;
}
