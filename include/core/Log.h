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
#include <string>

namespace ai::tambo::tmodeler {

/** Le journal : tout ce que TModeler a à dire passe par ici. */
class Log {
public:
    static int level;
    /** Où écrire ; la sortie standard par défaut. */
    static void to(std::function<void(const std::string& line)> writer);
    static void r(const std::string& s);
    static void d(const std::string& s);
    static void i(int level, const std::string& s);
    /** Une ligne « TModeler : … » : ce que le développeur doit savoir (écriture refusée, table incomplète…). */
    static void tm(const std::string& s);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Log;
}
