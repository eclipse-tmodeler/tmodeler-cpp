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
#include <QObject>
#include <QVariantList>

#include <TFlowViewModel.hpp>
#include <TVM.hpp>

#include "models.h"

class AuthorItem : public TItem<Author> {
    Q_OBJECT
    TM_QML_ITEM
};

/** Tous les auteurs. */
class AuthorViewModel : public TViewModel<Author> {
    Q_OBJECT
    TM_QML_VM(Author, AuthorItem)
};

class BookItem : public TItem<Book> {
    Q_OBJECT
    TM_QML_ITEM
};

/** Les livres que l'écran demande : c'est la base qui cherche et qui trie. */
class BookViewModel : public TViewModel<Book> {
    Q_OBJECT
    Q_PROPERTY(QString search MEMBER m_search WRITE setSearch NOTIFY asked)
    Q_PROPERTY(int minPages MEMBER m_minPages WRITE setMinPages NOTIFY asked)
    TM_QML_VM_COMPLETED(Book, BookItem)

    Tlist<Book> all() override {
        Book b;
        return tms.with(b).filter(b.title.like("%" + m_search.toStdString() + "%") && b.pages >= m_minPages).order(-b._id);
    }
    void setSearch(const QString& v) { m_search = v; changed(); emit asked(); }
    void setMinPages(int v) { m_minPages = v; changed(); emit asked(); }

    /** L'auteur d'une ligne : le lien amène son objet. */
    Q_INVOKABLE QString authorOf(int index) const { return index >= 0 && index < count() ? QString::fromStdString(objects()[index].author.get().name.get()) : QString(); }

signals:
    TM_QML_SIGNALS
    void asked();

private:
    QString m_search;
    int m_minPages = 0;
};

/** Ce que l'écran demande en une fois. */
class Library : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    /** Les livres d'un pays avec leur auteur, en une seule requête : le lien entre les deux n'est écrit nulle part ici. */
    Q_INVOKABLE QVariantList booksOf(const QString& country) const {
        const std::string from = country.toStdString();
        QVariantList r;
        for (const auto& [b, a] : Book::tms.merge(Author::tms, [&](auto& s, auto& b, auto& a) { s.order = +b.title; return a.country == from; }))
            r << QVariantMap{ { "title", QString::fromStdString(b.title.get()) }, { "pages", static_cast<int>(b.pages.get()) }, { "author", QString::fromStdString(a.name.get()) }, { "country", country } };
        return r;
    }
    /** Le total des pages d'un pays, calculé par la base sans charger les livres. */
    Q_INVOKABLE int pagesOf(const QString& country) const {
        const std::string from = country.toStdString();
        return static_cast<int>(Book::tms.calc(Author::tms, [&](auto& s, auto& b, auto& a) { s.filter = a.country == from; return b.pages.sum(); }).value().value_or(0));
    }
    Q_INVOKABLE int loans() const { return Loan::tms.size(); }
};
