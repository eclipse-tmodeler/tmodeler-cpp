/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <filesystem>
#include <iostream>

#include <TModeler.h>

using namespace ai::tambo::tmodeler;

/** Une ville, avec ses habitants : jamais moins d'un. */
class City : public TModel<City> {
    TM_SCHEMA(City, "essai.paquet", TF(name), TF(people))
    TextField name = TextField().notNull();
    IntField people = IntField().check([](auto& it) { return it >= 1; });
};
TM_MANAGER(City)

/** Enregistre un objet, le relit, et se fait refuser une mauvaise valeur : 0 si tout va bien. */
int main() {
    const auto dir = std::filesystem::temp_directory_path() / "tmodeler-essai-paquet";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    TModeler::start().init(Tdb::Builder().type(Tdb::Type::SQLITE).dbDir(dir.string()).dbName("villes.db").accept("essai.paquet").get());

    City lagos;
    lagos.name = "Lagos";
    lagos.people = 15000000;
    if (lagos.save() != 1) return 1;
    City nowhere;
    nowhere.name = "Nulle part";
    nowhere.people = 0;
    if (nowhere.save() != 0) return 2;
    const Tlist<City> big = City::tms.filter([](auto& c) { return c.people > 1000000; });
    if (big.size() != 1 || big[0].name.get() != "Lagos") return 3;
    std::cout << "TModeler installé : " << big[0].name.get() << ", " << big[0].people.get() << " habitants" << std::endl;
    return 0;
}
