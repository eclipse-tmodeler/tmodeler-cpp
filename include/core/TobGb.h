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

#include <limits>
#include <string>
#include <vector>

#include "JsonFwd.h"
#include "Tclass.h"
#include "Tserial.h"
#include "Treflexion.h"

namespace ai::tambo::tmodeler {

/** La base de tout objet de TModeler : il connaît sa classe, s'écrit en JSON et se relit. */
class TobGb : public Treflexion {
public:
    TobGb() = default;
    TobGb(const TobGb&) = default;
    /** Copie toutes les valeurs. Une valeur absente de [o] n'efface rien dans la base. */
    TobGb& operator=(const TobGb& o);

    Tserial& serial() override;
    Tclass& clazz() override;
    const Tclass& clazz() const { return const_cast<TobGb*>(this)->clazz(); }
    using TM_self = TobGb;
    void tm_schema_(Tclass&) {}

    /** L'objet en JSON ; une valeur absente n'y est pas. */
    std::string data() const;
    /** Le même, avec ces champs seulement (`nullptr` : tous), ou sans ceux-là. */
    std::string data(const std::vector<std::string>* includes, const std::vector<std::string>* excludes) const;
    Json toJson() const;
    /** Remplit les champs présents dans ce JSON ; les autres ne changent pas. Un texte illisible ne change rien. */
    void parse(const std::string& json);
    void parse(const char* json) { parse(std::string(json ? json : "")); }
    void parse(const Json& json);
    void fromJson(const Json& json);

    /** Faut-il suivre les liens de cet objet ? Oui, sauf demande contraire. */
    virtual void deepLinkResolve(bool enabled = true) { linked(enabled, _linkLevels); }
    void disableDeepLink(bool v = true) { deepLinkResolve(!v); }
    bool isDeepLinkResolve() const { return _linked; }
    /** Suit tout de suite les liens de cet objet. */
    virtual void resolveDeepLink() {}
    /** Le même réglage, avec le nombre de niveaux qu'on peut encore suivre à partir de lui : noté quand il est lu (`TDeepLink`). */
    void linked(bool enabled, int left);
    int linkLevels() const { return _linkLevels; }

    static constexpr bool TM_managed = false;

    virtual std::string toString() const { return data(); }

private:
    int _linkLevels = std::numeric_limits<int>::max();
    bool _linked = true;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::TobGb;
}
