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

#include <model/TModel.h>

/** Les modèles d'une application qui change de base en route, et ceux de deux applications qui partagent un modèle commun. */
namespace samples {

using namespace ai::tambo::tmodeler;

class Shelf : public TModel<Shelf> {
    TM_SCHEMA(Shelf, "ai.tambo.tmodeler.appsample.session", TF(name))
    TextField name;
};

/** Deux bocaux de la même étagère n'ont pas la même étiquette. */
class Jar : public TModel<Jar> {
    TM_SCHEMA(Jar, "ai.tambo.tmodeler.appsample.session", TF(label), TF(shelf))
    TextField label;
    ModelField<Shelf> shelf;
};

/** Un prêt : le bocal cité peut être dans une autre base. */
class Loan : public TModel<Loan> {
    TM_SCHEMA(Loan, "ai.tambo.tmodeler.engines", TF(jar))
    ModelField<Jar> jar;
};

/** Le modèle commun : chaque application en dérive pour avoir son propre média, sans récrire les champs. */
template <class T>
class BaseMedia : public TModel<T> {
    TM_SCHEMA_BASE(&(TModel<T>::clazz()), BaseMedia, "ai.tambo.tmodeler.appsample.base", TF(url))
    TextField url;
};

class GoMedia : public BaseMedia<GoMedia> {
    TM_SCHEMA_EXPLICIT(TMSuper(BaseMedia), GoMedia, "ai.tambo.tmodeler.appsample.go")
};

class ChatMedia : public BaseMedia<ChatMedia> {
    TM_SCHEMA_EXPLICIT(TMSuper(BaseMedia), ChatMedia, "ai.tambo.tmodeler.appsample.chat")
};

} // namespace samples
