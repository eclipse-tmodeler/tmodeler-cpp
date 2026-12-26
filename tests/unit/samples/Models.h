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
#include <field/secure/common/SecureBoolField.h>
#include <field/secure/common/SecureFloatField.h>
#include <field/secure/common/SecureIntField.h>
#include <field/secure/common/SecureTextField.h>
#include <security/TSecure.h>

/*
 * Les modèles d'exemple des essais, les mêmes qu'en Kotlin (`samples/Models.kt`, `RuleModels.kt`, `SecureModels.kt`).
 *
 * Un modèle : une classe qui dérive de `TModel<MaClasse>`, un champ par colonne, `TM_SCHEMA` qui les nomme,
 * et `TM_MANAGER(MaClasse)` dans un fichier `.cpp` : c'est lui qui crée `MaClasse::tms`, la porte d'entrée.
 */
namespace samples {

using namespace ai::tambo::tmodeler;

enum class Status { DRAFT, PUBLISHED, ARCHIVED };
TM_ENUM(Status, Status::DRAFT, Status::PUBLISHED, Status::ARCHIVED)

class Author : public TModel<Author> {
    TM_SCHEMA(Author, "ai.tambo.tmodeler.samples", TF(name), TF(email), TF(age), TF(rating), TF(active))
    TextField name;
    TextField email = TextField().unique();
    IntField age = IntField().defaults(0);
    FloatField rating;
    BoolField active = BoolField().defaults(true);
};

class Tag : public TModel<Tag> {
    TM_SCHEMA(Tag, "ai.tambo.tmodeler.samples", TF(label))
    TextField label;
};

class Book : public TModel<Book> {
    TM_SCHEMA(Book, "ai.tambo.tmodeler.samples", TF(title), TF(pages), TF(status), TF(author), TF(tags))
    TextField title;
    IntField pages = IntField().defaults(0);
    EnumField<Status> status = EnumField<Status>().defaults(Status::DRAFT);
    ModelField<Author> author;          // un livre a UN auteur
    ListField<Tag> tags;                // un livre a PLUSIEURS tags
};

/** Pour les champs « temps » et « json ». */
class Note : public TModel<Note> {
    TM_SCHEMA(Note, "ai.tambo.tmodeler.samples", TF(text), TF(at), TF(payload))
    TextField text;
    TimeField at;
    JsonField payload;
};

// ---------------------------------------------------------------- des règles, et des liens qui réagissent à une suppression

class Clinic : public TModel<Clinic> {
    TM_SCHEMA(Clinic, "ai.tambo.tmodeler.samples", TF(name), TF(beds))
    TextField name;
    IntField beds = IntField().check([](auto& it) { return it >= 1; });
};

/** Part avec sa clinique. */
class Room : public TModel<Room> {
    TM_SCHEMA(Room, "ai.tambo.tmodeler.samples", TF(name), TF(clinic))
    TextField name;
    ModelField<Clinic> clinic = ModelField<Clinic>().onDelete(TF::CASCADE);
};

/** Retient sa salle ; part avec sa clinique. */
class Visit : public TModel<Visit> {
    TM_SCHEMA(Visit, "ai.tambo.tmodeler.samples", TF(title), TF(start), TF(end), TF(room), TF(clinic))
    TextField title;
    TimeField start, end;
    ModelField<Room> room = ModelField<Room>().onDelete(TF::RESTRICT);
    ModelField<Clinic> clinic = ModelField<Clinic>().onDelete(TF::CASCADE);
};

/** Un arbre : une branche part avec son tronc. */
class Branch : public TModel<Branch> {
    TM_SCHEMA(Branch, "ai.tambo.tmodeler.samples", TF(name), TF(parent))
    TextField name;
    ModelField<Branch> parent = ModelField<Branch>().onDelete(TF::CASCADE);
};

/** Jamais utilisé avant son essai : sa table existe déjà, comme au démarrage d'une application déjà installée. */
class Locker : public TModel<Locker> {
    TM_SCHEMA(Locker, "ai.tambo.tmodeler.samples", TF(name), TF(clinic))
    TextField name;
    ModelField<Clinic> clinic = ModelField<Clinic>().onDelete(TF::CASCADE);
};

class Safe : public TModel<Safe> {
    TM_SCHEMA(Safe, "ai.tambo.tmodeler.samples", TF(code))
    IntField code = IntField().secure(TSymmetric()).check([](auto& it) { return it >= 100; });
};

/** Champs chiffrés : `.secure(...)` sur n'importe quel champ, la valeur garde son type. */
class SecretNote : public TModel<SecretNote> {
    TM_SCHEMA(SecretNote, "ai.tambo.tmodeler.samples", TF(content), TF(amount), TF(rate), TF(flag), TF(dm), TF(mail))
    TextField content = TextField().secure(TSymmetric());
    IntField amount = IntField().secure(TSymmetric());
    FloatField rate = FloatField().secure(TSymmetric());
    BoolField flag = BoolField().defaults(false).secure(TSymmetric());
    TextField dm = TextField().secure(TAsymmetric());
    TextField mail = TextField().secure(THybrid());
};

/** Les mêmes, chiffrés d'avance : `SecureTextField` pour `TextField().secure(TSymmetric())`. */
class Wallet : public TModel<Wallet> {
    TM_SCHEMA(Wallet, "ai.tambo.tmodeler.samples", TF(phone), TF(pin), TF(balance), TF(open))
    SecureTextField phone = SecureTextField().notNull();
    SecureIntField pin = SecureIntField().check([](auto& it) { return it >= 1000; });
    SecureFloatField balance;
    SecureBoolField open = SecureBoolField().defaults(true);
};

} // namespace samples
