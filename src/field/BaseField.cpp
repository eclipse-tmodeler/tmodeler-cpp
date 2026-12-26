/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "field/base/BaseField.h"

#include "core/Tclass.h"
#include "core/TobGb.h"
#include "extension/security/TSecurityEngine.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

const std::string& BaseField::name() const {
    static const std::string none;
    if (_attr) return _attr->name;
    const BaseField* s = source();
    return s ? s->name() : none;
}

const Tsettings& BaseField::settings() const {
    static const Tsettings none;
    if (_conf) return *_conf;
    if (_attr) {
        const BaseField& first = _attr->model();
        if (&first != this && first._conf) return *first._conf;
    }
    return none;
}

Tsettings& BaseField::edit() {
    if (!_conf) _conf = std::make_shared<Tsettings>(settings());
    else if (_conf.use_count() > 1) _conf = std::make_shared<Tsettings>(*_conf);
    return *_conf;
}

void BaseField::mark(BaseField& f, const BaseField& from, Top op, std::string script) {
    f._attr = from._attr;
    Tsettings& s = f.edit();
    s.aggr = op;
    s.script = std::move(script);
    s.source = from.source() ? from.source() : &from;
}

bool BaseField::empty() const {
    if (absent(_value)) return true;
    const auto* s = std::get_if<std::string>(&_value);
    return s && s->empty();
}

void BaseField::assign(Tany v) {
    if (_secured && !absent(v)) {
        std::string to, clear = cellText(v);
        if (!settings().to.empty()) std::swap(to, edit().to);
        if (!TSecurityEngine::isSealed(clear)) {
            if (clear.compare(0, TV_PENDING.size(), TV_PENDING) == 0) {           // écrit par `secure(texte, destinataire)`
                const std::size_t end = clear.find('\0', TV_PENDING.size());
                to = clear.substr(TV_PENDING.size(), end - TV_PENDING.size());
                clear = clear.substr(end + 1);
            }
            clear = TModeler::getInstance().securityEngine().seal(clear, *settings().secure, to);
        }
        v = std::move(clear);
    }
    setValue(std::move(v));
    _cleared = absent(_value);
}

void BaseField::seal(std::shared_ptr<const TSecure> scheme) {
    edit().secure = std::move(scheme);
    _secured = true;
    if (!absent(_value)) _value = cellText(_value);          // une valeur par défaut : pas de chiffrement à la construction du modèle
}

Tany BaseField::opened(const std::string& reader) const {
    const auto* s = std::get_if<std::string>(&_value);
    if (!s) return _value;
    const std::optional<std::string> clear = TModeler::getInstance().securityEngine().open(*s, reader);
    if (!clear) return Tany();
    return _type == TFtype::INTEGER || _type == TFtype::REAL ? asNumber(Tany(*clear)) : Tany(*clear);
}

/**
 * L'objet entier est-il en train d'être copié ? Sa clé, copiée la première, est alors déjà la même des deux côtés
 * (`TobGb::operator=` a mis chaque champ à sa place). Une valeur absente de l'original n'a pas été vidée par l'application :
 * elle ne doit rien effacer dans la base.
 */
bool BaseField::whole(const BaseField& o) const {
    if (!_bound || !o._bound || _attr != o._attr) return false;
    const Tattr* key = _attr->owner().getAttr("_id");
    if (!key || key == _attr) return true;
    return key->of(_attr->object(*this)).getValue() == key->of(o._attr->object(o)).getValue();
}

BaseField& BaseField::operator=(const BaseField& o) {
    if (this == &o) return *this;
    const bool emptied = absent(o._value) && !absent(_value) && !whole(o);
    _value = o._value;
    _cleared = o._cleared || emptied;
    return *this;
}

BaseField& BaseField::operator=(BaseField&& o) noexcept {
    if (this == &o) return *this;
    const bool emptied = absent(o._value) && !absent(_value) && !whole(o);
    _value = std::move(o._value);
    _cleared = o._cleared || emptied;
    return *this;
}

Tgroup operator&&(const BaseField& a, const BaseField& b) { return Tgroup({ &a, &b }); }

Tgroup::operator bool() const {
    for (const BaseField* f : _all) {
        const Tany v = asNumber(f->getValue());
        if (absent(v) || v == Tany(std::int64_t(0)) || v == Tany(0.0) || v == Tany(std::string())) return false;
    }
    return true;
}

} // namespace ai::tambo::tmodeler
