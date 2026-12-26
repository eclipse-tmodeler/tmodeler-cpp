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
#include <memory>
#include <string>
#include <vector>

#include "../db/Tdb.h"

namespace ai::tambo::tmodeler {

/**
 * Une application côté serveur (Go, Chat…) : son nom, ses bases et sa bande passante.
 *
 * `bandwidth` est un poids relatif : avec `Go.bandwidth(10)` et `Chat.bandwidth(5)`, Go reçoit deux fois plus de processus réseau
 * parallèles que Chat tant que les deux sont actifs. Il change à tout moment, selon l'écran où l'on se trouve.
 *
 * Les bases se déclarent comme attributs (`Tdb& main = db(…)`), puis `TModeler::getInstance().connect(app)`.
 */
class TApp {
public:
    explicit TApp(std::string name, int bandwidth = 1, std::string root = "");
    virtual ~TApp() = default;
    TApp(const TApp&) = delete;
    TApp& operator=(const TApp&) = delete;

    const std::string name, root;
    int bandwidth() const { return _bandwidth; }
    void bandwidth(int v);

    Tdb& db(std::shared_ptr<Tdb> v);
    Tdb& db(std::unique_ptr<Tdb> v) { return db(std::shared_ptr<Tdb>(std::move(v))); }
    const std::vector<std::shared_ptr<Tdb>>& dbs() const { return _dbs; }
    std::vector<std::string> dbNames() const;

    /**
     * Ce que les `onSync` des modèles de l'application ont en commun : le nom du modèle précédé de celui de l'application (`Go_ride`),
     * et le chemin sous sa racine. `std::shared_ptr<TServerConfigBase> onSync() override { return app.sync(TModel::onSync(), "ride", "rides/"); }`
     */
    std::shared_ptr<TServerConfigBase> sync(std::shared_ptr<TServerConfigBase> config, const std::string& model, const std::string& path) const;
    /** Le même, pour une fonctionnalité (le chemin seul). */
    std::shared_ptr<TServerConfigBase> sync(std::shared_ptr<TServerConfigBase> config, const std::string& path) const;

private:
    std::atomic<int> _bandwidth;
    std::vector<std::shared_ptr<Tdb>> _dbs;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::modeler {
    using ::ai::tambo::tmodeler::TApp;
}
