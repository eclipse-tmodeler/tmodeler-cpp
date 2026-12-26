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
#include <vector>

#include "TtableField.h"

namespace ai::tambo::tmodeler {

/** La description d'une table : son nom, ses colonnes, ses clés. */
class TtableDriver {
public:
    explicit TtableDriver(std::string name = "", std::vector<TtableField> fields = {}, std::vector<std::string> primaryKeys = {})
        : _name(std::move(name)), _fields(std::move(fields)), _keys(std::move(primaryKeys)) {}
    void addField(const TtableField& f) { _fields.push_back(f); }
    const std::string& getName() const { return _name; }
    const std::vector<TtableField>& columns() const { return _fields; }
    const std::vector<std::string>& keys() const { return _keys; }
    /** Le texte `CREATE TABLE`. */
    std::string toScript() const;

private:
    std::string _name;
    std::vector<TtableField> _fields;
    std::vector<std::string> _keys;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::TtableDriver;
}
