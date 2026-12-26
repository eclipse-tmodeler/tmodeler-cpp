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
#include <memory>
#include <string>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "Tattr.h"

namespace ai::tambo::tmodeler {

class TmsGb;

/** Une classe : son nom, son package, ses champs. Un seul objet `Tclass` par classe, lu une seule fois par `Treflector`. */
class Tclass {
public:
    explicit Tclass(std::type_index type = typeid(void));
    ~Tclass();
    Tclass(const Tclass&) = delete;
    Tclass& operator=(const Tclass&) = delete;

    // ------------------------------------------------------------ écrit par TM_SCHEMA
    Tclass& super(const Tclass* v) { _super = v; return *this; }
    Tclass& package(std::string v);
    Tclass& db(std::string v) { _db = std::move(v); return *this; }
    template <typename... Args>
    Tclass& fields(Args&&... args) {
        static_assert((std::is_same_v<std::decay_t<Args>, Tentry> && ...), "TM_SCHEMA : ecris chaque champ avec TF(...) ou TM_IGNORE(...)");
        (_entries.push_back(std::forward<Args>(args)), ...);
        return *this;
    }

    // ------------------------------------------------------------ lu par tout le reste
    const std::type_index& type() const { return _type; }
    const Tclass* super() const { return _super; }
    /** Tous les champs, ceux de la classe mère d'abord. */
    const AttrList& getAttrs() const { return _attrs; }
    /** Le même, avec ou sans ceux de la classe mère. */
    std::vector<const Tattr*> getFields(bool includeSup = true) const;
    /** Le champ de ce nom ; `nullptr` s'il n'existe pas. */
    const Tattr* getAttr(const std::string& name) const;
    const Tattr* getField(const std::string& name) const { return getAttr(name); }
    /** Le champ rangé à cette place de l'objet ; `nullptr` si ce n'est pas le début d'un champ. */
    const Tattr* at(std::ptrdiff_t place) const;
    std::vector<std::string> fieldsKeys() const;
    std::vector<std::string> geoFieldsKeys() const;
    bool hasGeo() const { return _hasGeo; }
    /** Ses liens vers un autre objet, et ses listes de liens ; ceux que TModeler ajoute pour lui-même compris. */
    const std::vector<const Tattr*>& links() const { return _links; }
    const std::vector<const Tattr*>& lists() const { return _lists; }
    /** Un objet neuf, comme il sort de son constructeur : les tables sont décrites à partir de lui. */
    const TobGb& prototype() const { return *_prototype; }
    /** Un nouvel objet de cette classe. */
    std::shared_ptr<TobGb> create() const { return _creator(); }
    /** Le nombre d'octets d'un objet, et où commence sa partie `TobGb`. */
    std::size_t size() const { return _size; }
    std::ptrdiff_t start() const { return _start; }
    /** `X::tms`, où sont écrites les règles du modèle ; `nullptr` pour une classe sans table. */
    TmsGb* manager() const { return _manager; }

    std::string name() const;
    const std::string& getPackage() const { return _package; }
    const std::string& getDb() const { return _db; }
    const std::string& geTdb() const { return _db; }
    /** Le nom de la table : `shop_Order`. */
    const std::string& modelName() const { return _modelName; }
    const std::string& getModelName() const { return _modelName; }

    /** À combien de générations de [parent] : 0 = la même, 1 = sa mère… ; -1 : pas de la famille. */
    int descendsFrom(const Tclass& parent) const;
    bool equals(const Tclass& other) const { return _type == other._type; }
    bool operator==(const Tclass& other) const { return equals(other); }
    bool operator!=(const Tclass& other) const { return !equals(other); }

private:
    friend class Treflector;
    std::type_index _type;
    const Tclass* _super = nullptr;
    std::string _package, _db, _modelName;
    std::vector<Tentry> _entries;
    AttrList _attrs;
    std::vector<const Tattr*> _links, _lists;
    std::unordered_map<std::string, std::size_t> _byName;
    std::unordered_map<std::ptrdiff_t, std::size_t> _byPlace;
    std::unique_ptr<TobGb> _prototype;
    std::function<std::shared_ptr<TobGb>()> _creator;
    std::size_t _size = 0;
    std::ptrdiff_t _start = 0;
    TmsGb* _manager = nullptr;
    bool _hasGeo = false;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Tclass;
}
