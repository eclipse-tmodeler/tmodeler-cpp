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

/*
 * Tout TModeler d'un coup : `#include <TModeler.h>`.
 *
 * Un fichier qui n'a besoin que d'une partie se compile plus vite avec elle seule : `<model/TModel.h>` pour écrire un modèle et
 * lire sa table, `<modeler/TModeler.h>` pour démarrer, `<scheduler/TFlowX.h>` pour une liste qui se charge en défilant…
 */

#include "core/Log.h"
#include "feature/TBand.h"                                       // demander au serveur
#include "feature/TFeature.h"
#include "field/TFields.hpp"                                     // les champs
#include "field/media/AudioField.h"
#include "field/media/DocField.h"
#include "field/media/FileField.h"
#include "field/media/ImageField.h"
#include "field/media/VideoField.h"
#include "field/secure/common/SecureBoolField.h"
#include "field/secure/common/SecureFloatField.h"
#include "field/secure/common/SecureIntField.h"
#include "field/secure/common/SecureTextField.h"
#include "field/utils/geometry/GeoBuilder.h"
#include "intelligence/agent/TAgent.h"                           // l'intelligence
#include "intelligence/assistant/TAssistant.h"
#include "intelligence/learn/TClassifier.h"
#include "intelligence/learn/TDeepNet.h"
#include "intelligence/learn/TLearner.h"
#include "intelligence/learn/TNeuralNet.h"
#include "intelligence/learn/TNeuron.h"
#include "intelligence/learn/TRecommender.h"
#include "intelligence/tools/TAiTools.h"
#include "model/TModel.h"                                        // les modèles
#include "model/TModelRegistry.h"
#include "model/TmEventBus.h"
#include "modeler/TApp.h"                                        // le programme
#include "modeler/TModeler.h"
#include "ms/Tms.h"                                              // les tables
#include "ms/ext/TMirror.h"
#include "ms/observer/TModelCallback.h"
#include "ms/result/TqResult.h"
#include "notifs/Tnc.h"                                          // les notifications, les directs
#include "rtc/TMlc.h"
#include "rtc/TRtc.h"
#include "scheduler/MainDispatcher.h"                            // les fils d'exécution et les flux
#include "scheduler/StateFlow.h"
#include "scheduler/TFlow.h"
#include "scheduler/TFlowX.h"
#include "scheduler/TGate.h"
#include "scheduler/TmsExtensions.h"
#include "security/TSecurityKit.h"                               // la sécurité
#include "security/TSecurityTools.h"
