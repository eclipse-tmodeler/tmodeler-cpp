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

#include <cstddef>
#include <string>

namespace ai::tambo::tmodeler {

/**
 * Lit une liste JSON objet par objet, sans la charger d'un coup en mémoire.
 * Une accolade écrite À L'INTÉRIEUR d'un texte ne compte pas.
 */
class JsonReader {
public:
    explicit JsonReader(const std::string& json);
    bool hasNext();
    /** Le texte de l'objet suivant. */
    std::string nextObject();

protected:
    JsonReader(const std::string& json, std::size_t from);

private:
    void skipSpaces();
    void skipComma();
    const std::string& _json;
    std::size_t _index = 0;
};

/** La même chose, pour la liste rangée sous une clé : `{"ok": true, "items": [ … ]}`. */
class JsonKeyArrayReader : public JsonReader {
public:
    JsonKeyArrayReader(const std::string& json, const std::string& key);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::JsonKeyArrayReader;
    using ::ai::tambo::tmodeler::JsonReader;
}
