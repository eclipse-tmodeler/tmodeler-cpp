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
#include <string>
#include "core/TAgentDeepBase.h"
#include "core/TAiToolsDeepBase.h"
#include "core/TAssistantDeepBase.h"
#include "core/TLearnDeepBase.h"

namespace ai::tambo::tmodeler {

/**
 * La prise de l'intelligence artificielle : celle-ci ne fait rien ; TAi branche la sienne par `TModeler::start().intelligence(…)`. Les outils
 * de `ai::tambo::tmodeler::intelligence` passent leur travail aux parties profondes ci-dessous, inactives sans elle.
 */
class TAiEngine {
public:
    virtual ~TAiEngine() = default;
    virtual void train(const std::string& /*data*/) {}
    virtual std::string predict(const std::string& data) { return data; }

    /** Les modèles du serveur ([TAiTools]). */
    std::shared_ptr<TAiToolsDeepBase> toolsDeep = std::make_shared<TAiToolsDeepBase>();
    /** Des phrases aux commandes de l'application ([TAgent]). */
    std::shared_ptr<TAgentDeepBase> agentDeep = std::make_shared<TAgentDeepBase>();
    /** Le personnage ([TAssistant]). */
    std::shared_ptr<TAssistantDeepBase> assistantDeep = std::make_shared<TAssistantDeepBase>();

    std::shared_ptr<TRecommenderDeepBase> recommenderDeep = std::make_shared<TRecommenderDeepBase>();
    std::shared_ptr<TClassifierDeepBase> classifierDeep = std::make_shared<TClassifierDeepBase>();
    std::shared_ptr<TLearnerDeepBase> learnerDeep = std::make_shared<TLearnerDeepBase>();
    std::shared_ptr<TNeuronDeepBase> neuronDeep = std::make_shared<TNeuronDeepBase>();
    std::shared_ptr<TNeuralNetDeepBase> neuralNetDeep = std::make_shared<TNeuralNetDeepBase>();
    std::shared_ptr<TDeepNetDeepBase> deepNetDeep = std::make_shared<TDeepNetDeepBase>();
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::extension::intelligence {
    using ::ai::tambo::tmodeler::TAiEngine;
}
