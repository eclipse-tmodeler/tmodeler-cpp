/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "models.h"

#include <filesystem>
#include <vector>

TM_MANAGER(Author)
TM_MANAGER(Book)
TM_MANAGER(Loan)

namespace {

Author author(const char* name, const char* country) {
    Author a;
    a.name = name;
    a.country = country;
    a.save();
    return a;
}

Book book(const char* title, int pages, const Author& by) {
    Book b;
    b.title = title;
    b.pages = pages;
    b.author = by;
    b.save();
    return b;
}

void firstData() {
    const Author chinua = author("Chinua Achebe", "Nigeria"), mariama = author("Mariama Bâ", "Sénégal");
    const Author ngugi = author("Ngũgĩ wa Thiong'o", "Kenya"), mongo = author("Mongo Beti", "Cameroun");
    const std::vector<Book> books = {
        book("Le monde s'effondre", 254, chinua), book("Une si longue lettre", 165, mariama), book("Un chant écarlate", 250, mariama),
        book("Pétales de sang", 520, ngugi), book("Ville cruelle", 224, mongo), book("Le pauvre Christ de Bomba", 281, mongo),
    };
    Tlist<Loan> loans;
    for (int i = 1; i <= 5000; i++) {
        Loan l;
        l.number = i;
        l.reader = "Lecteur " + std::to_string(1 + i * 7 % 240);
        l.book = books[static_cast<std::size_t>(i * 5 % 6)];
        loans.add(l);
    }
    loans.save();                                               // les 5 000 en une seule écriture
}

} // namespace

void startTModeler(const std::string& dir) {
    std::filesystem::create_directories(std::filesystem::u8path(dir));
    TModeler::start().init(Tdb::Builder().type(Tdb::Type::SQLITE).dbDir(dir).dbName("essai.db").accept("essai.livres").get());
    TGate::dataAwait([] { if (Author::tms.isEmpty()) firstData(); });
}
