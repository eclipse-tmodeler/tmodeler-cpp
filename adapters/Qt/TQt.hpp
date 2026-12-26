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
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QString>
#include <QThread>
#include <QVariant>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include <core/Json.h>
#include <core/TobGb.h>
#include <field/advanced/BoolField.h>
#include <scheduler/MainDispatcher.h>

namespace ai::tambo::tmodeler {

/** Entre TModeler et Qt : le fil de l'écran, et des valeurs que QML sait lire. */
class TQt {
public:
    /** Fait [task] sur le fil de l'écran : tout de suite si on y est, dès qu'il est libre sinon. C'est là que va `TGate::main`. */
    static void post(std::function<void()> task) {
        QCoreApplication* app = QCoreApplication::instance();
        if (!app || QThread::currentThread() == app->thread()) task();
        else QMetaObject::invokeMethod(app, std::move(task), Qt::QueuedConnection);
    }

    /** La valeur d'un champ, déchiffrée s'il est chiffré ; `undefined` en QML s'il n'en a pas. */
    static QVariant value(const BaseField& field) {
        const Tany v = field.clearValue();
        if (const auto* i = std::get_if<std::int64_t>(&v)) return dynamic_cast<const BoolField*>(&field) ? QVariant(*i != 0) : QVariant(static_cast<qlonglong>(*i));
        if (const auto* d = std::get_if<double>(&v)) return *d;
        const auto* s = std::get_if<std::string>(&v);
        if (!s) return {};
        if (!field.isJson()) return QString::fromStdString(*s);
        const Json json = Json::parse(*s, nullptr, false);
        return json.is_discarded() ? QVariant() : value(json);
    }

    static QVariant value(const Json& v) {
        switch (v.type()) {
            case Json::value_t::boolean: return v.get<bool>();
            case Json::value_t::number_integer:
            case Json::value_t::number_unsigned: return static_cast<qlonglong>(v.get<std::int64_t>());
            case Json::value_t::number_float: return v.get<double>();
            case Json::value_t::string: return QString::fromStdString(v.get_ref<const std::string&>());
            case Json::value_t::array: {
                QVariantList r;
                for (const Json& one : v) r.append(value(one));
                return r;
            }
            case Json::value_t::object: {
                QVariantMap r;
                for (auto i = v.begin(); i != v.end(); ++i) r.insert(QString::fromStdString(i.key()), value(i.value()));
                return r;
            }
            default: return {};
        }
    }

    /** Un objet entier : un nom de champ, sa valeur. Un champ sans valeur n'y est pas. */
    static QVariantMap map(const TobGb& object) {
        QVariantMap r;
        for (const Tattr& a : object.clazz().getAttrs()) {
            QVariant v = value(a.of(object));
            if (v.isValid()) r.insert(QString::fromStdString(a.name), std::move(v));
        }
        return r;
    }

    /** Remplit [object] avec ce que QML donne : `{ title: "Lagos", pages: 120 }`. */
    static void fill(TobGb& object, const QVariantMap& data) {
        object.parse(QJsonDocument(QJsonObject::fromVariantMap(data)).toJson(QJsonDocument::Compact).toStdString());
    }

private:
    /** Il suffit d'inclure l'adaptateur : `TGate::main` va dès le départ sur le fil de l'écran. */
    [[maybe_unused]] inline static const bool _plugged = (MainDispatcher::with(post), true);
};

/** La base des listes de l'adaptateur : prévenue de n'importe quel fil, elle change le moins de lignes possible. */
class TListModel : public QAbstractListModel {
public:
    explicit TListModel(QObject* parent = nullptr) : QAbstractListModel(parent), _bell(std::make_shared<Bell>(this)) {}
    ~TListModel() override { _bell->leave(); }

protected:
    /** Ce qui prévient la liste. Gardé par ceux qui l'appellent, il survit à la liste, et ne fait alors plus rien. */
    class Bell {
    public:
        explicit Bell(TListModel* model) : _model(model) {}
        /** De n'importe quel fil : la liste se remettra à jour sur le sien, une fois pour plusieurs appels rapprochés. */
        void ring() {
            const std::lock_guard<std::mutex> lock(_mutex);
            if (!_model || _ringing) return;
            _ringing = true;
            QMetaObject::invokeMethod(_model, [this, model = _model] { heard(); model->changed(); }, Qt::QueuedConnection);
        }
        void leave() { const std::lock_guard<std::mutex> lock(_mutex); _model = nullptr; }

    private:
        void heard() { const std::lock_guard<std::mutex> lock(_mutex); _ringing = false; }
        std::mutex _mutex;
        TListModel* _model;
        bool _ringing = false;
    };

    /** Il y a du neuf : appelé sur le fil de la liste. */
    virtual void changed() = 0;

    /**
     * [rows] devient [now]. Ce qui est pareil au début et à la fin ([same]) ne bouge pas : l'écran garde sa place, et ne refait que
     * les lignes d'entre les deux.
     */
    template <class List, class Same>
    void become(List& rows, List now, const Same& same) {
        const int before = static_cast<int>(rows.size()), after = static_cast<int>(now.size());
        int head = 0, tail = 0;
        while (head < before && head < after && same(rows[head], now[head])) head++;
        while (tail < before - head && tail < after - head && same(rows[before - 1 - tail], now[after - 1 - tail])) tail++;
        const int gone = before - head - tail, come = after - head - tail, kept = gone < come ? gone : come;
        if (gone > kept) {
            beginRemoveRows(QModelIndex(), head + kept, head + gone - 1);
            rows.erase(rows.begin() + head + kept, rows.begin() + head + gone);
            endRemoveRows();
        }
        if (come > kept) {
            beginInsertRows(QModelIndex(), head + kept, head + come - 1);
            rows = std::move(now);
            endInsertRows();
        }
        else rows = std::move(now);
        if (kept > 0) emit dataChanged(index(head, 0), index(head + kept - 1, 0));
    }

    const std::shared_ptr<Bell> _bell;
};

} // namespace ai::tambo::tmodeler
