/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "field/media/FileField.h"
#include "model/TBaseModel.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

namespace {

template <class F>
void eachMedia(const TBaseModel& item, F f) {
    for (const Tattr& a : item.clazz().getAttrs()) if (a.model().isMedia()) f(a, static_cast<const FileFieldGb&>(a.of(item)));
}

} // namespace

std::map<std::string, TFile> TBaseModel::getMedias() const {
    std::map<std::string, TFile> all;
    eachMedia(*this, [&](const Tattr& a, const FileFieldGb& f) {
        if (!f.exists()) return;
        TFile file = f.file();
        if (file.exists()) all.emplace(std::to_string(_id.get()) + "." + a.name, std::move(file));
    });
    return all;
}

void TBaseModel::notifyMedias(const std::string& host, const std::string& /*mediaHost*/) {
    eachMedia(*this, [&](const Tattr& a, const FileFieldGb& f) { if (f.exists()) a.of(*this).setValue(Tany(host + f.file().path())); });
}

std::vector<std::string> TBaseModel::getMediaFields(bool contentMedia) const {
    std::vector<std::string> all;
    if (contentMedia) eachMedia(*this, [&](const Tattr& a, const FileFieldGb&) { all.push_back(a.name); });
    return all;
}

void TBaseModel::clearMedias(bool contentMedia) {
    if (contentMedia) eachMedia(*this, [&](const Tattr& a, const FileFieldGb&) { a.of(*this).setValue(Tany()); });
}

} // namespace ai::tambo::tmodeler
