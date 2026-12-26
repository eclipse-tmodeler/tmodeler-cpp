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
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <db/TdbAtomic.h>
#include <model/TModel.h>
#include <ms/Tms.h>

#include "TQt.hpp"

namespace ai::tambo::tmodeler {

template <typename T>
class TItem;

/**
 * La table d'un modèle, dans une liste QML ; elle se remet à jour toute seule, quel que soit le fil qui a écrit :
 *
 *     class NoteItem : public TItem<Note> { Q_OBJECT TM_QML_ITEM };
 *     class NoteViewModel : public TViewModel<Note> { Q_OBJECT TM_QML_VM(Note, NoteItem) };
 *     qmlRegisterType<NoteViewModel>("models", 1, 0, "NoteViewModel");
 *
 * En QML, chaque champ a son nom : `delegate: Text { text: model.title }`.
 *
 * [all] dit ce qu'elle montre : toute la table, ou ce que sa classe décide (`return tms.with(n).filter(…).order(-n._id);`).
 * Il est relu à chaque changement : pour une très longue liste, prendre un `TFlowX` et [TFlowViewModel].
 */
template <typename T>
class TViewModel : public TListModel {
public:
    explicit TViewModel(QObject* parent = nullptr) : TListModel(parent), _watch(std::make_shared<Watch>(_bell)) {
        int role = Qt::UserRole;
        for (const std::string& key : tms.fieldsKeys()) {
            m_roles[++role] = QByteArray::fromStdString(key);
            m_roleNames[key] = role;
        }
        tms.addObserver(_watch);
    }
    ~TViewModel() override { tms.removeObserver(_watch); }

    /** Ce que la liste montre. */
    virtual Tlist<T> all() { return tms.all(); }

    // ------------------------------------------------------------ ce que lit la liste QML
    int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : count(); }
    QHash<int, QByteArray> roleNames() const override { return m_roles; }
    QVariant data(const QModelIndex& index, int role) const override {
        const auto name = m_roles.constFind(role);
        return name == m_roles.constEnd() ? QVariant() : field(index.isValid() ? index.row() : -1, QString::fromUtf8(*name));
    }

    // ------------------------------------------------------------ lire
    Q_INVOKABLE int count() const { return static_cast<int>(objects().size()); }
    Q_INVOKABLE bool isEmpty() const { return objects().empty(); }
    /** Une ligne entière : `{ _id: 4, title: "Lagos" }`. */
    Q_INVOKABLE QVariantMap data(int index) { return has(index) ? TQt::map(objects()[index]) : QVariantMap(); }
    /** Un seul champ d'une ligne. */
    Q_INVOKABLE QVariant field(int index, const QString& name) const {
        if (!has(index)) return {};
        const T& object = objects()[index];
        const Tattr* attr = object.clazz().getAttr(name.toStdString());
        return attr ? TQt::value(attr->of(object)) : QVariant();
    }
    /** La ligne de l'objet qui a cette clé locale (`_id`) ; -1 s'il n'y est pas. */
    Q_INVOKABLE int indexOf(int key) const { return objects().indexOf(key); }
    std::int64_t keyAt(int index) const { return has(index) ? objects()[index]._id.get() : 0; }
    template <typename Ti>
    QObject* get(int index) { return has(index) ? new Ti(index, this) : nullptr; }
    Q_INVOKABLE QObject* get(int index) { return get<TItem<T>>(index); }
    const Tlist<T>& objects() const { return const_cast<TViewModel*>(this)->shown(); }

    // ------------------------------------------------------------ écrire : faux, et `errorOccurred` avec la raison, si c'est refusé
    Q_INVOKABLE bool create(const QVariantMap& data) {
        T object;
        TQt::fill(object, data);
        return written([&] { return object.create(); });
    }
    Q_INVOKABLE bool update(int index, const QVariantMap& data) {
        if (!has(index)) return failed(index);
        T object = objects()[index];
        TQt::fill(object, data);
        return written([&] { return object.update(); });
    }
    Q_INVOKABLE bool remove(int index) {
        if (!has(index)) return failed(index);
        T object = objects()[index];
        return written([&] { return object.del(); });
    }

    // ------------------------------------------------------------ choisir ce qu'on montre, sans changer [all]
    /** Relit tout, et enlève les filtres. */
    Q_INVOKABLE void refresh() {
        _asked.clear();
        changed();
        if (count() > 0) emit_dataChanged(index(0, 0), index(count() - 1, 0));
    }
    /** Seulement les lignes où ce champ a cette valeur ; plusieurs filtres s'ajoutent, jusqu'à [refresh]. */
    Q_INVOKABLE void filter(const QString& key, const QVariant& value) {
        const std::string name = key.toStdString();
        filterInCpp([name, value](const T& o) {
            const Tattr* attr = o.clazz().getAttr(name);
            return attr && TQt::value(attr->of(o)) == value;
        });
    }
    void filterInCpp(std::function<bool(const T&)> predicate) {
        _asked.push_back([predicate = std::move(predicate)](Tlist<T>& list) {
            list.erase(std::remove_if(list.begin(), list.end(), [&](const T& o) { return !predicate(o); }), list.end());
        });
        changed();
    }
    /** Seulement [limit] lignes, après en avoir passé [offset]. */
    Q_INVOKABLE void loadMore(int offset, int limit) {
        _asked.clear();
        _asked.push_back([offset, limit](Tlist<T>& list) {
            const int from = std::clamp(offset, 0, static_cast<int>(list.size())), to = std::clamp(from + std::max(limit, 0), from, static_cast<int>(list.size()));
            list = list.subList(from, to);
        });
        changed();
    }

protected:
    // Les signaux d'une classe QML sont écrits par `TM_QML_SIGNALS` ; `TM_QML_VM_COMPLETED` les relie à ces fonctions.
    virtual void emit_dataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QVector<int>& roles = QVector<int>()) { emit dataChanged(topLeft, bottomRight, roles); }
    virtual void emit_errorOccurred(const QString& message) { Log::tm(message.toStdString()); }
    virtual void emit_countChanged() {}

    /** La table a changé, ou ce qu'on en montre : relit, et ne touche que ce qui a bougé. */
    void changed() override {
        const std::set<std::int64_t> keys = _watch->take();
        _read = true;
        Tlist<T> now = all();
        for (const auto& only : _asked) only(now);
        const std::size_t before = m_objects.size();
        this->become(m_objects, std::move(now), [&](const T& a, const T& b) { return a._id.get() == b._id.get() && !keys.count(b._id.get()); });
        if (before != m_objects.size()) emit_countChanged();
    }

    Tms<T> tms;
    Tlist<T> m_objects;
    QHash<int, QByteArray> m_roles;
    std::map<std::string, int> m_roleNames;

private:
    /** Retient les clés de ce qui change, et prévient la liste. */
    class Watch : public TModelObserver {
    public:
        explicit Watch(std::shared_ptr<typename TViewModel::Bell> bell) : _bell(std::move(bell)) {}
        void onModelChange(KeysType& keys) override {
            {
                const std::lock_guard<std::mutex> lock(_mutex);
                _keys.insert(keys.begin(), keys.end());
            }
            _bell->ring();
        }
        void onSave(KeysType&) override {}
        void onCreate(KeysType&) override {}
        void onUpdate(KeysType&) override {}
        void onDelete(KeysType&) override {}
        std::set<std::int64_t> take() {
            const std::lock_guard<std::mutex> lock(_mutex);
            return std::exchange(_keys, {});
        }

    private:
        const std::shared_ptr<typename TViewModel::Bell> _bell;
        std::mutex _mutex;
        std::set<std::int64_t> _keys;
    };

    bool has(int index) const { return index >= 0 && index < count(); }
    /** Lue quand on la demande pour la première fois : la classe de l'application est alors entière, avec son [all]. */
    Tlist<T>& shown() {
        if (!_read) {
            _read = true;
            _watch->take();
            m_objects = all();
        }
        return m_objects;
    }
    template <typename F>
    bool written(const F& write) {
        std::string why = "rien n'a été enregistré";
        try { if (TdbAtomic::strictly(true, write) > 0) return true; }
        catch (const std::exception& e) { why = e.what(); }
        emit_errorOccurred(QString::fromStdString(why));
        return false;
    }
    bool failed(int index) {
        emit_errorOccurred(QStringLiteral("pas de ligne %1 : la liste en a %2").arg(index).arg(count()));
        return false;
    }

    const std::shared_ptr<Watch> _watch;
    std::vector<std::function<void(Tlist<T>&)>> _asked;
    bool _read = false;
};

} // namespace ai::tambo::tmodeler
