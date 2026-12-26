/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/data/TmsAdapter.h"
#include <algorithm>
#include "db/Tdb.h"
#include "extension/synchronization/TSyncEngine.h"
#include "field/base/BaseField.h"
#include "field/utils/TDeepLink.h"
#include "modeler/TModeler.h"
#include "ms/TmsGb.h"

namespace ai::tambo::tmodeler {

std::vector<TtableField> TmsAdapter::columns(const Tclass& c) {
    const AttrList& attrs = c.getAttrs();
    const auto keys = std::count_if(attrs.begin(), attrs.end(), [](const Tattr& a) { return a.model().getConstraints().isPrimaryKey(); });
    std::vector<TtableField> all;
    for (const Tattr& a : attrs) {
        const BaseField& f = a.model();
        TFconstraints words = f.getConstraints();
        const TFtype type = f.getType() == TFtype::TEXT && f.getMaxLen() > 0 ? TFtype::VARCHAR : f.getType();
        TtableField column(a.name, tf_str(type));
        // Un index sur chaque lien et sur chaque champ `indexed()` ; un champ unique a déjà le sien.
        const bool link = f.link() && !f.isCoreField();
        column.indexed((link || words.isIndexed()) && !words.isUnique() && !words.isPrimaryKey());
        if (words.isPrimaryKey() && keys > 1) words.removeIfExist(TF::PRIMARY_KEY);
        if (words.isForeignKey()) {
            words.removeIfExist(TF::FOREIGN_KEY);
            if (const Tclass* target = f.getTargetModel()) column.targetTable(target->modelName()).targetField(f.getTargetField()).onDelete(tf_str(f.getOnDelete()));
        }
        column.defaultValue(f.getValue()).constraints(words.str()).maxlen(f.getMaxLen());
        f.describe(column);
        all.push_back(std::move(column));
    }
    return all;
}

std::shared_ptr<const Tcontent> TmsAdapter::content(const Tclass& c) {
    auto r = std::make_shared<Tcontent>();
    for (const Tattr& a : c.getAttrs()) {
        const BaseField& f = a.model();
        r->media = r->media || f.isMedia();
        if (f.isCoreField() || a.name == "_id" || a.name == "id") continue;
        r->model = r->model || f.link();
        r->list = r->list || f.links();
        r->dict = r->dict || f.isJson();
        if (f.getConstraints().isNotNull() && absent(f.getValue())) r->required.push_back(&a);
        if (!f.rules().empty()) r->ruled.push_back(&a);
        if (f.getConstraints().isUnique()) r->unique.push_back(&a);
    }
    r->link = r->model || r->list;
    return r;
}

bool TmsAdapter::prepare(TmsCore& core, Tdb& db) {
    const Tclass& c = core.klass();
    if (const auto t = db.known(c.modelName())) if (t->content) return true;
    std::vector<std::string> keys;
    for (const Tattr& a : c.getAttrs()) if (a.model().getConstraints().isPrimaryKey()) keys.push_back(a.name);
    const auto table = std::make_shared<Ttable>(TtableDriver(c.modelName(), columns(c), std::move(keys)));
    table->model = &c;
    table->content = core.shape().content;
    if (!db.createTable(table)) return false;
    if (const auto mine = core.callbacks()) db.addObserver(c.modelName(), mine);
    if (TmsGb* tms = c.manager()) {
        const auto config = static_cast<const TBaseModel&>(c.prototype()).onSync();
        if (config && config->isConfig()) TModeler::getInstance().syncEngine().observe(*tms);
    }
    return true;
}

int TmsAdapter::load(const Trow& row, int at, TBaseModel& item, bool linked, int left) {
    const AttrList& attrs = item.clazz().getAttrs();
    if (absent(row.cell(at))) {                             // la colonne `_id`, toujours la première
        item.null(true);
        return at + static_cast<int>(attrs.size());
    }
    for (const Tattr& a : attrs) {
        Tany v = row.cell(at++);
        if (!absent(v)) a.of(item).loaded(std::move(v));
    }
    if (!linked || left != TDeepLink::UNLIMITED) item.linked(linked, left);
    return at;
}

// ---------------------------------------------------------------- ce qui est noté une fois par classe

std::string TmsCore::columns(const Tclass& c, const std::string& name) {
    std::string r;
    for (const Tattr& a : c.getAttrs()) {
        const std::string column = name + "." + a.name, read = a.model().fromSql(column);
        r += (r.empty() ? "" : ", ") + (read == column ? column : read + " AS " + a.name);
    }
    return r;
}

const TmsCore::Shape& TmsCore::shape() {
    std::call_once(_once, [this] {
        const Tclass& c = klass();
        const std::string& name = c.modelName();
        _shape.columns = columns(c, name);
        _shape.byKey = "SELECT " + _shape.columns + " FROM " + name + " WHERE " + name + "._id = ?";
        _shape.byId = "SELECT " + _shape.columns + " FROM " + name + " WHERE " + name + ".id = ?";
        _shape.content = TmsAdapter::content(c);
    });
    return _shape;
}

std::shared_ptr<TModelCallback> TmsCore::callbacks() const {
    std::lock_guard<std::mutex> g(_lock);
    return _callbacks;
}

std::shared_ptr<TModelCallback> TmsCore::callbacks(bool create) {
    std::lock_guard<std::mutex> g(_lock);
    if (!_callbacks && create) _callbacks = std::make_shared<TModelCallback>();
    return _callbacks;
}

} // namespace ai::tambo::tmodeler
