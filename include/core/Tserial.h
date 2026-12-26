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

#include <string>

#include "JsonFwd.h"
#include "Tany.h"

namespace ai::tambo::tmodeler {

class BaseField;

/**
 * Comment un champ s'écrit en JSON, et se relit. Une valeur absente ne s'écrit pas ; un `null` reçu ne change rien.
 * On en écrit un autre pour changer la façon de faire d'une classe : `TM_SERIAL(MonSerial())`.
 */
class Tserial {
public:
    virtual ~Tserial() = default;
    virtual void serialize(Json& json, const std::string& key, const BaseField& field) const;
    virtual void deserialize(const Json& json, const std::string& key, BaseField& field) const;
};

/** Une valeur JSON, telle que la base la garde : un objet ou une liste devient son texte. */
Tany cell(const Json& v);
/** L'inverse. */
Json toJsonValue(const Tany& v);

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Tserial;
}
