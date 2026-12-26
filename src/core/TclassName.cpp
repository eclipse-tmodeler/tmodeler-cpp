/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/TclassName.h"

#include <cstdlib>

#ifdef __GNUG__
#include <cxxabi.h>
#endif

namespace ai::tambo::tmodeler {

std::string classQualifiedName(const std::type_info& type) {
    std::string n = type.name();
#ifdef __GNUG__
    int status = -1;
    if (char* real = abi::__cxa_demangle(n.c_str(), nullptr, nullptr, &status)) {
        if (status == 0) n = real;
        std::free(real);
    }
#endif
    for (const std::string word : { "class ", "struct ", "enum " }) {        // écrits par Visual Studio
        for (std::size_t at; (at = n.find(word)) != std::string::npos && (at == 0 || !std::isalnum(static_cast<unsigned char>(n[at - 1])));) n.erase(at, word.size());
    }
    return n;
}

std::string className(const std::type_info& type) {
    const std::string n = classQualifiedName(type);
    const std::size_t at = n.rfind("::", n.find('<'));
    return at == std::string::npos ? n : n.substr(at + 2);
}

} // namespace ai::tambo::tmodeler
