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

#include <string>

#include <TModeler.h>

using namespace ai::tambo::tmodeler;

/** Un auteur, et son pays. */
class Author : public TModel<Author> {
    TM_SCHEMA(Author, "essai.livres", TF(name), TF(country))
    TextField name = TextField().notNull();
    TextField country;
};

/** Un livre : il a un titre, au moins une page, et un auteur qu'on ne peut plus supprimer. */
class Book : public TModel<Book> {
    TM_SCHEMA(Book, "essai.livres", TF(title), TF(pages), TF(author))
    TextField title = TextField().notNull();
    IntField pages = IntField().check([](auto& it) { return it >= 1; });
    ModelField<Author> author = ModelField<Author>().onDelete(TF::RESTRICT);
};

/** Un prêt de ce livre. */
class Loan : public TModel<Loan> {
    TM_SCHEMA(Loan, "essai.livres", TF(number), TF(reader), TF(book))
    IntField number = IntField().unique();
    TextField reader;
    ModelField<Book> book = ModelField<Book>().onDelete(TF::CASCADE);
};

/** Ouvre la base dans ce dossier ; au premier lancement, y met 4 auteurs, 6 livres et 5 000 prêts. */
void startTModeler(const std::string& dir);
