/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "modeler/TApp.h"
#include <algorithm>
#include <stdexcept>
#include "extension/synchronization/core/TServerConfigBase.h"
#include "feature/TBand.h"

namespace ai::tambo::tmodeler {

TApp::TApp(std::string name, int bandwidth, std::string root)
    : name(std::move(name)), root(std::move(root)), _bandwidth(std::max(1, bandwidth)) {}

void TApp::bandwidth(int v) {
    _bandwidth = std::max(1, v);
    TBand::rebalance();
}

Tdb& TApp::db(std::shared_ptr<Tdb> v) {
    if (!v) throw std::invalid_argument("TApp " + name + " : base absente");
    _dbs.push_back(std::move(v));
    return *_dbs.back();
}

std::vector<std::string> TApp::dbNames() const {
    std::vector<std::string> all;
    for (const auto& d : _dbs) all.push_back(d->dbName);
    return all;
}

std::shared_ptr<TServerConfigBase> TApp::sync(std::shared_ptr<TServerConfigBase> config, const std::string& model, const std::string& path) const {
    if (config) config->with(name + "_" + model, root + path, "");
    return config;
}

std::shared_ptr<TServerConfigBase> TApp::sync(std::shared_ptr<TServerConfigBase> config, const std::string& path) const {
    if (config) config->with(root + path);
    return config;
}

} // namespace ai::tambo::tmodeler
