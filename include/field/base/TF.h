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

#include <cstdint>
#include <string>

/** Un champ à enregistrer, dans `TM_SCHEMA(Road, "shop", TF(name), TF(length))`. */
#define TF(k) (k >> #k)
/** Un champ volontairement laissé de côté : ni enregistré, ni envoyé. */
#define TM_IGNORE(k) (k >> #k).ignore()

namespace ai::tambo::tmodeler {

/** Les contraintes d'un champ, ce qui arrive quand l'objet qu'il cite est supprimé, et le format d'une date. */
enum class TF {
    NONE,
    PRIMARY_KEY,
    AUTOINCREMENT,
    NOT_NULL,
    UNIQUE,
    CHECK,
    FOREIGN_KEY,
    DEFAULT,
    INDEX,
    CASCADE,
    SET_NULL,
    NO_ACTION,
    RESTRICT,
    SET_DEFAULT,
    CURRENT_TIMESTAMP,
    DATE,
    DATE_TIME
};

std::string tf_str(TF value);

/** Les contraintes d'un champ, chacune une fois. */
class TFconstraints {
public:
    void addIfNotExist(TF v) { _all |= bit(v); }
    void removeIfExist(TF v) { _all &= ~bit(v); }
    bool has(TF v) const { return (_all & bit(v)) != 0; }

    bool isPrimaryKey() const { return has(TF::PRIMARY_KEY); }
    bool isAutoIncrement() const { return has(TF::AUTOINCREMENT); }
    bool isNotNull() const { return has(TF::NOT_NULL); }
    bool isUnique() const { return has(TF::UNIQUE); }
    bool isCheck() const { return has(TF::CHECK); }
    bool isForeignKey() const { return has(TF::FOREIGN_KEY); }
    bool isDefault() const { return has(TF::DEFAULT); }
    bool isIndexed() const { return has(TF::INDEX); }

    std::string toString() const;
    /**
     * Les mots écrits dans la définition de la colonne. Les autres n'y vont jamais : l'index et le lien ont leur propre
     * ligne, et la règle (`check`) est vérifiée par TModeler.
     */
    std::string str() const;

private:
    static std::uint32_t bit(TF v) { return 1u << static_cast<unsigned>(v); }
    std::uint32_t _all = 0;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::base {
    using ::ai::tambo::tmodeler::TF;
    using ::ai::tambo::tmodeler::TFconstraints;
}
