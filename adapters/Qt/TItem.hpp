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

#include <QObject>
#include <QPointer>
#include <QVariantMap>

#include "TViewModel.hpp"

namespace ai::tambo::tmodeler {

/** Une ligne d'un [TViewModel], tenue par QML : elle suit son objet, même quand il change de place. */
template <typename T>
class TItem : public QObject {
public:
    explicit TItem(QObject* parent = nullptr) : QObject(parent), m_index(-1) {}
    TItem(int index, TViewModel<T>* viewModel, QObject* parent = nullptr)
        : QObject(parent), m_index(index), m_viewModel(viewModel), _key(viewModel ? viewModel->keyAt(index) : 0) {}

    QVariantMap get() const { return m_viewModel ? m_viewModel->data(place()) : QVariantMap(); }
    void set(const QVariantMap& data) { if (m_viewModel) m_viewModel->update(place(), data); }

protected:
    /** Où est son objet maintenant ; -1 s'il n'est plus dans la liste. */
    int place() const { return _key ? m_viewModel->indexOf(static_cast<int>(_key)) : m_index; }

    int m_index;
    QPointer<TViewModel<T>> m_viewModel;

private:
    std::int64_t _key = 0;
};

} // namespace ai::tambo::tmodeler
