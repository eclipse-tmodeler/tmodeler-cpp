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
#include <utility>

#include <extension/synchronization/core/TServerConfigBase.h>
#include <model/TModel.h>
#include <notifs/TncSignal.h>

/** Des modèles qui ont une adresse sur le serveur, et le signal de ses notifications. */
namespace samples {

using namespace ai::tambo::tmodeler;

class Address : public TServerConfigBase {
public:
    explicit Address(std::string model) : _model(std::move(model)) {}
    std::optional<std::string> getModelName() const override { return _model; }

private:
    std::string _model;
};

class Topic : public TModel<Topic> {
    TM_SCHEMA(Topic, "ai.tambo.tmodeler.samples", TF(name))
    TextField name;
    std::shared_ptr<TServerConfigBase> onSync() const override { return std::make_shared<Address>("App_topic"); }
};

class Message : public TModel<Message> {
    TM_SCHEMA(Message, "ai.tambo.tmodeler.samples", TF(content), TF(topic), TF(read))
    TextField content;
    ModelField<Topic> topic;
    BoolField read = BoolField().defaults(false);
    std::shared_ptr<TServerConfigBase> onSync() const override { return std::make_shared<Address>("App_message"); }
};

class Signal : public TncSignal<Signal> {
    TM_SCHEMA_EXPLICIT(TMSuper(TncSignal), Signal, "ai.tambo.tmodeler.samples")
};

} // namespace samples
