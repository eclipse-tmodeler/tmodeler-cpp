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

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include "../../db/TModelObserver.h"

namespace ai::tambo::tmodeler {

class BaseField;
class TmsGb;

/** Un abonnement à un seul objet : ce que rend `x.onChange(…)`. Il dure jusqu'à `X::tms.removeObserver(…)`. */
class Twatch : public TModelObserver {
public:
    /** Ce qu'il attend : un enregistrement, une modification, une suppression, une annonce sans enregistrement (`emit`). */
    enum Kind { CHANGE = 1, UPDATE = 2, DELETED = 4, EMIT = 8 };
    /** Reçoit l'objet tel qu'il est maintenant ; tel qu'on le connaissait, s'il n'est plus dans la base. */
    using Read = std::function<void(TBaseModel& now)>;

    /** [copy] : une copie de l'objet, gardée par l'abonnement. Un objet pas encore enregistré est suivi dès qu'il l'est. */
    static std::shared_ptr<TModelObserver> start(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, Read read);
    /** Appelle [read] pour chaque champ dont la valeur a changé ; pour ce champ seulement si [only] le nomme. */
    static std::shared_ptr<TModelObserver> fields(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, const std::string& only, std::function<void(const BaseField&)> read);

    Twatch(TBaseModel& item, std::shared_ptr<TBaseModel> copy, int kinds, Read read);
    void onModelChange(KeysType& keys) override { if (_kinds & CHANGE) changed(keys); }
    void onSave(KeysType&) override {}
    void onCreate(KeysType&) override {}
    void onUpdate(KeysType& keys) override { if (_kinds & UPDATE) changed(keys); }
    void onDelete(KeysType& keys) override { if ((_kinds & DELETED) && concerns(keys)) _read(*_copy); }
    void onEmit(TBaseModel& item) override;

private:
    std::int64_t key();
    bool concerns(const KeysType& keys);
    void changed(const KeysType& keys);

    const TmsGb& _tms;
    const std::weak_ptr<TBaseModel*> _item;
    const std::shared_ptr<TBaseModel> _copy;
    std::atomic<std::int64_t> _key;
    const int _kinds;
    const Read _read;
};

} // namespace ai::tambo::tmodeler
