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

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVariant>
#include <memory>
#include <string>
#include <vector>

#include <scheduler/TFlowX.h>

#include "TQt.hpp"

namespace ai::tambo::tmodeler {

/**
 * Un [TFlowX] dans une liste QML : elle demande la suite toute seule quand on arrive en bas.
 *
 *     TFlowX flow(25);
 *     flow.from(Order::tms, [](auto& s, auto& o) { s.order = -o._id; }).merge(Customer::tms);
 *     TFlowViewModel orders(flow);
 *     engine.rootContext()->setContextProperty("orders", &orders);
 *
 * En QML, chaque modèle de la ligne a son nom, avec une minuscule, et les champs du premier s'écrivent aussi tout seuls :
 *
 *     ListView { model: orders; delegate: Text { text: model.ref + " : " + model.customer.name } }
 *
 * Un même modèle pris deux fois : `order`, puis `order2`. Un modèle sans objet sur cette ligne vaut `null`.
 */
class TFlowViewModel : public TListModel {
public:
    explicit TFlowViewModel(const TFlowX& flow, QObject* parent = nullptr) : TListModel(parent), _flow(flow) {
        const auto tell = [bell = _bell] { bell->ring(); };
        _seen.push_back(_flow.rows.collect([tell](const std::vector<TFlowX::Row>&) { tell(); }));
        _seen.push_back(_flow.isLoading.collect([tell](const bool&) { tell(); }));
    }
    ~TFlowViewModel() override { for (const auto& one : _seen) one->stop(); }

    TFlowX& flow() { return _flow; }
    const std::vector<TFlowX::Row>& rows() const { return _rows; }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : static_cast<int>(_rows.size()); }

    QHash<int, QByteArray> roleNames() const override {
        QHash<int, QByteArray> r;
        for (std::size_t i = 0; i < _names.size(); i++) r[Qt::UserRole + 1 + static_cast<int>(i)] = _names[i].name;
        return r;
    }

    QVariant data(const QModelIndex& index, int role) const override {
        const int name = role - Qt::UserRole - 1;
        if (!index.isValid() || index.row() >= rowCount() || name < 0 || name >= static_cast<int>(_names.size())) return {};
        const TBaseModel& object = _rows[index.row()][_names[name].step];
        if (_names[name].attr) return TQt::value(_names[name].attr->of(object));
        return object.isNull() ? QVariant::fromValue(nullptr) : QVariant(TQt::map(object));
    }

    bool canFetchMore(const QModelIndex& parent) const override { return !parent.isValid() && !_flow.isComplete.value() && !_flow.isLoading.value(); }
    void fetchMore(const QModelIndex& parent) override { if (!parent.isValid()) _flow.load(); }

protected:
    void changed() override {
        std::vector<TFlowX::Row> now = _flow.rows.value();
        if (_names.empty() && !now.empty()) name(now.front());
        this->become(_rows, std::move(now), [](const TFlowX::Row& a, const TFlowX::Row& b) { return &a.items() == &b.items(); });
    }

private:
    /** Ce que QML demande : un modèle de la ligne, ou un champ ([attr]) du premier. */
    struct Name { QByteArray name; std::size_t step; const Tattr* attr; };

    /** Les noms sont ceux des modèles de la première ligne reçue : elles ont toutes les mêmes. */
    void name(const TFlowX::Row& row) {
        const auto taken = [&](const QByteArray& v) { return std::any_of(_names.begin(), _names.end(), [&](const Name& n) { return n.name == v; }); };
        for (std::size_t step = 0; step < row.size(); step++) {
            QString base = QString::fromStdString(row[step].clazz().name());
            base[0] = base[0].toLower();
            QByteArray one = base.toUtf8();
            for (int i = 2; taken(one); i++) one = (base + QString::number(i)).toUtf8();
            _names.push_back({ one, step, nullptr });
        }
        for (const Tattr& a : row.root().clazz().getAttrs()) {
            const QByteArray one = QByteArray::fromStdString(a.name);
            if (!taken(one)) _names.push_back({ one, 0, &a });
        }
    }

    TFlowX _flow;
    std::vector<std::shared_ptr<Tcollector>> _seen;
    std::vector<TFlowX::Row> _rows;
    std::vector<Name> _names;
};

} // namespace ai::tambo::tmodeler
