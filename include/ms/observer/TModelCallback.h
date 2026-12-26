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
#include <mutex>
#include <vector>
#include "../../db/TModelObserver.h"

namespace ai::tambo::tmodeler {

/** Reçoit les clés des objets qui viennent de changer. */
using ModelCallback = std::function<void(KeysType& keys)>;
using Callback = ModelCallback;
/** Reçoit ce qu'il faut envoyer au serveur ; [res] attend les ids une fois l'envoi fini. */
using ServerCallback = std::function<void(KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config)>;

/** Des fonctions qui veulent être prévenues, une liste par événement : ce que remplissent `X::tms.onSave(…)`, `onCreate(…)`… */
class TModelCallback : public TModelObserver {
public:
    void addOnChangeCallback(ModelCallback c) { _change.add(std::move(c)); }
    void addOnSaveCallback(ModelCallback c) { _save.add(std::move(c)); }
    void addOnCreateCallback(ModelCallback c) { _create.add(std::move(c)); }
    void addOnUpdateCallback(ModelCallback c) { _update.add(std::move(c)); }
    void addOnDeleteCallback(ModelCallback c) { _delete.add(std::move(c)); }
    void addOnServeCreateCallback(ServerCallback c) { _serveCreate.add(std::move(c)); }
    void addOnServeUpdateCallback(ServerCallback c) { _serveUpdate.add(std::move(c)); }
    void addOnServeDeleteCallback(ServerCallback c) { _serveDelete.add(std::move(c)); }
    void addOnServeRefreshCallback(ServerCallback c) { _serveRefresh.add(std::move(c)); }

    void onModelChange(KeysType& keys) override { _change.call(keys); }
    void onSave(KeysType& keys) override { _save.call(keys); }
    void onCreate(KeysType& keys) override { _create.call(keys); }
    void onUpdate(KeysType& keys) override { _update.call(keys); }
    void onDelete(KeysType& keys) override { _delete.call(keys); }
    void onServeCreate(KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config) override { _serveCreate.call(ids, res, config); }
    void onServeUpdate(KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config) override { _serveUpdate.call(ids, res, config); }
    void onServeDelete(KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config) override { _serveDelete.call(ids, res, config); }
    void onServeRefresh(KeysType& ids, const ResultCallback& res, const std::shared_ptr<RequestConfigBase>& config) override { _serveRefresh.call(ids, res, config); }

private:
    /** Un abonné peut en ajouter un autre pendant qu'on l'appelle : la liste appelée est une copie. */
    template <class F>
    class Calls {
    public:
        void add(F f) { if (!f) return; std::lock_guard<std::mutex> g(_lock); _all.push_back(std::move(f)); }
        template <class... A>
        void call(KeysType& keys, const A&... more) {
            std::vector<F> now;
            { std::lock_guard<std::mutex> g(_lock); now = _all; }
            for (const F& f : now) f(keys, more...);
        }
    private:
        std::mutex _lock;
        std::vector<F> _all;
    };

    Calls<ModelCallback> _change, _save, _create, _update, _delete;
    Calls<ServerCallback> _serveCreate, _serveUpdate, _serveDelete, _serveRefresh;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::observer {
    using ::ai::tambo::tmodeler::ModelCallback;
    using ::ai::tambo::tmodeler::ServerCallback;
    using ::ai::tambo::tmodeler::TModelCallback;
}
