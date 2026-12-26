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

#include <memory>
#include <string>
#include <vector>

namespace ai::tambo::tmodeler {

class Tdb;

/** L'ancienne façon de décrire une application : ses dossiers, son serveur, ses bases. */
class TModelerListener {
public:
    virtual ~TModelerListener() = default;
    virtual std::string onLoadMediaTmpDir() = 0;
    virtual std::string onLoadMediaDir(const std::string& dir) = 0;
    virtual std::string onLoadBaseDir(const std::string& dir) = 0;
    virtual std::string onLoadMediaHost() = 0;
    virtual std::string onLoadServerHost() = 0;
    virtual std::string onLoadBaseUrl() = 0;
    virtual std::string onLoadVersion() = 0;
    virtual std::string onLoadDBdir(const std::string& dir) = 0;
    virtual std::vector<std::shared_ptr<Tdb>> onLoadBases(const std::vector<std::shared_ptr<Tdb>>& bases) = 0;
    virtual void onServerAccessChange(bool connected) = 0;
    virtual void onPrepareSync() = 0;
};

/** Le même, avec une réponse à tout : on ne récrit que ce qui change. */
class TModelerCallback : public TModelerListener {
public:
    std::string onLoadMediaTmpDir() override { return "tmp"; }
    std::string onLoadMediaDir(const std::string& dir) override { return dir; }
    std::string onLoadBaseDir(const std::string& dir) override { return dir; }
    std::string onLoadMediaHost() override { return "media"; }
    std::string onLoadServerHost() override { return ""; }
    std::string onLoadBaseUrl() override { return ""; }
    std::string onLoadVersion() override { return ""; }
    std::string onLoadDBdir(const std::string& dir) override { return dir; }
    std::vector<std::shared_ptr<Tdb>> onLoadBases(const std::vector<std::shared_ptr<Tdb>>& bases) override { return bases; }
    void onServerAccessChange(bool) override {}
    void onPrepareSync() override {}
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::modeler {
    using ::ai::tambo::tmodeler::TModelerCallback;
    using ::ai::tambo::tmodeler::TModelerListener;
}
