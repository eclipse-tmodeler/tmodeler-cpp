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

#include "core/RequestConfigBase.h"
#include "core/TFeatureDeepBase.h"
#include "core/TncDeepBase.h"
#include "core/TRtcDeepBase.h"
#include "core/TseCache.h"
#include "core/TServerConfigBase.h"

namespace ai::tambo::tmodeler {

/** La prise de la synchronisation : celle-ci ne fait rien ; TBridge branche la sienne par `TModeler::start().synchronization(…)`. */
class TSyncEngine {
public:
    virtual ~TSyncEngine() = default;
    virtual void observe(const TmsGb& tms);
    virtual void listen(const TmsGb& tms);
    virtual std::shared_ptr<TServerConfigBase> newServerConfig() { return std::make_shared<TServerConfigBase>(); }

    std::shared_ptr<TFeatureDeepBase> featureDeep = std::make_shared<TFeatureDeepBase>();
    /** Le moteur profond des notifications instantanées (`Tnc`). */
    std::shared_ptr<TncDeepBase> tncDeep = std::make_shared<TncDeepBase>();
    /** Le moteur profond des lives (`TRtc`). */
    std::shared_ptr<TRtcDeepBase> rtcDeep = std::make_shared<TRtcDeepBase>();
    std::shared_ptr<TseCache> cache = std::make_shared<TseCache>();
    bool concurrencyReadWrite = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::synchronization {
    using ::ai::tambo::tmodeler::TSyncEngine;
}
