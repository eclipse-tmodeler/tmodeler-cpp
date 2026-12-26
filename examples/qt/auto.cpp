/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include <QCoreApplication>
#include <QEventLoop>
#include <chrono>
#include <functional>
#include <iostream>

#include "viewmodels.hpp"

namespace {

int failed = 0;

void step(const char* what, bool good) {
    std::cout << (good ? "  OK      " : "  ÉCHEC   ") << what << std::endl;
    if (!good) failed++;
}

bool until(const std::function<bool()>& condition) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > end) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return true;
}

} // namespace

/** `--auto` : les mêmes gestes que l'écran, sans écran ; 0 si tout va bien. */
int autoRun() {
    BookViewModel books;
    QString refused;
    QObject::connect(&books, &BookViewModel::errorOccurred, &books, [&](const QString& why) { refused = why; });
    step("les 6 livres du départ sont là", books.count() == 6);

    AuthorViewModel authors;
    const int mongo = [&] { for (int i = 0; i < authors.count(); i++) if (authors.field(i, "name") == QVariant("Mongo Beti")) return authors.field(i, "_id").toInt(); return 0; }();
    step("créer un livre", books.create({ { "title", "Mission terminée" }, { "pages", 210 }, { "author", -mongo } }));
    step("il arrive dans la liste", until([&] { return books.count() == 7; }) && books.field(0, "title") == QVariant("Mission terminée"));
    step("son lien amène l'auteur", books.authorOf(0) == "Mongo Beti");
    step("le relire dans la base", TGate::dataResult([] { return Book::tms.filter([](auto& b) { return b.title == "Mission terminée"; }).first().pages.get(); }) == 210);

    step("0 page : refusé", !books.create({ { "title", "Vide" }, { "pages", 0 } }));
    step("et la raison est dite", refused == "Book.pages = 0 : règle pages >= 1");
    step("rien n'a été enregistré", Book::tms.size() == 7);

    books.setSearch("CHANT");
    step("chercher par titre", books.count() == 1 && books.field(0, "title") == QVariant("Un chant écarlate"));
    books.setSearch("");
    books.setMinPages(250);
    step("au moins 250 pages", books.count() == 4);
    books.setMinPages(0);

    Library library;
    const QVariantList senegal = library.booksOf("Sénégal");
    step("fusion : les livres du Sénégal avec leur auteur", senegal.size() == 2 && senegal[0].toMap().value("author") == QVariant("Mariama Bâ"));
    step("calcul : leurs pages, sans les charger", library.pagesOf("Sénégal") == 415);

    TFlowX flow(25);
    flow.from(Loan::tms, [](auto& s, auto& l) { s.order = -l.number; }).merge(Book::tms).merge(Author::tms);
    TFlowViewModel loans(flow);
    const auto more = [&] { const int n = loans.rowCount(); loans.fetchMore(QModelIndex()); return until([&] { return loans.rowCount() == n + 25 && !flow.isLoading.value(); }); };
    step("TFlowX : les 25 premiers prêts sur 5 000", more() && loans.rows()[0].root<Loan>().number.get() == 5000);
    step("puis les 25 suivants", more() && loans.rows()[49].root<Loan>().number.get() == 4951);
    step("chaque ligne a son livre et son auteur", !loans.rows()[49].at<Book>(1).title.get().empty() && !loans.rows()[49].at<Author>(2).name.get().empty());

    step("supprimer un livre", books.remove(0) && until([&] { return books.count() == 6; }));
    refused.clear();
    step("un auteur encore cité ne se supprime pas", !authors.remove(0));
    std::cout << (failed ? "  des étapes ont échoué : " + std::to_string(failed) : std::string("  tout va bien")) << std::endl;
    return failed;
}
