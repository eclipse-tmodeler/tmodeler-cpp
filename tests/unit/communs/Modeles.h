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

/** Modèles du cahier d'essais commun (tests-communs/cas.json). Mêmes noms, mêmes champs et mêmes tables que dans la version Kotlin. */
namespace communs {

using namespace ai::tambo::tmodeler;

// ---- données partagées, lues par tous les cas de filtres, de fusion et de calculs
class Customer : public TModel<Customer> {
    TM_SCHEMA(Customer, "ai.tambo.tmodeler.communs", TF(name), TF(city))
    TextField name, city;
};

class Product : public TModel<Product> {
    TM_SCHEMA(Product, "ai.tambo.tmodeler.communs", TF(label), TF(price), TF(cost))
    TextField label;
    IntField price = IntField().defaults(0), cost = IntField().defaults(0);
};

enum class Kind { SHOP, WEB };
TM_ENUM(Kind, Kind::SHOP, Kind::WEB)

class Order : public TModel<Order> {
    TM_SCHEMA(Order, "ai.tambo.tmodeler.communs", TF(ref), TF(customer), TF(product), TF(total), TF(note), TF(paid), TF(at), TF(kind))
    TextField ref;
    ModelField<Customer> customer;
    ModelField<Product> product;
    FloatField total = FloatField().defaults(0.0);
    TextField note = TextField().defaults("");
    BoolField paid = BoolField().defaults(false);
    TimeField at;
    EnumField<Kind> kind = EnumField<Kind>().defaults(Kind::SHOP);
};

class Basket : public TModel<Basket> {
    TM_SCHEMA(Basket, "ai.tambo.tmodeler.communs", TF(ref), TF(products), TF(kinds))
    TextField ref;
    ListField<Product> products;
    EnumsField<Kind> kinds;
};

// ---- fusions : deux liens vers le même modèle, un modèle lié à lui-même, des messages rangés par salon
class Contact : public TModel<Contact> {
    TM_SCHEMA(Contact, "ai.tambo.tmodeler.communs", TF(name), TF(boss))
    TextField name;
    ModelField<Contact> boss;
};

class Letter : public TModel<Letter> {
    TM_SCHEMA(Letter, "ai.tambo.tmodeler.communs", TF(title), TF(sender), TF(receiver))
    TextField title;
    ModelField<Contact> sender, receiver;
};

class Room : public TModel<Room> {
    TM_SCHEMA(Room, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Post : public TModel<Post> {
    TM_SCHEMA(Post, "ai.tambo.tmodeler.communs", TF(room), TF(text), TF(rank))
    ModelField<Room> room;
    TextField text;
    IntField rank = IntField().defaults(0);
};

// ---- liens : un poème cite son poète et ses thèmes
class Poet : public TModel<Poet> {
    TM_SCHEMA(Poet, "ai.tambo.tmodeler.communs", TF(name), TF(age))
    TextField name;
    IntField age = IntField().defaults(0);
};

class Theme : public TModel<Theme> {
    TM_SCHEMA(Theme, "ai.tambo.tmodeler.communs", TF(label))
    TextField label;
};

class Poem : public TModel<Poem> {
    TM_SCHEMA(Poem, "ai.tambo.tmodeler.communs", TF(title), TF(poet), TF(themes))
    TextField title;
    ModelField<Poet> poet;
    ListField<Theme> themes;
};

// ---- calculs et écritures groupées : chaque cas a ses tickets, réunis par `batch`
class Shop : public TModel<Shop> {
    TM_SCHEMA(Shop, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Ticket : public TModel<Ticket> {
    TM_SCHEMA(Ticket, "ai.tambo.tmodeler.communs", TF(batch), TF(number), TF(note), TF(shop))
    TextField batch;
    IntField number = IntField().defaults(0).check([](auto& v) { return v >= 0; });
    TextField note = TextField().defaults("");
    ModelField<Shop> shop;
};

class Coupon : public TModel<Coupon> {
    TM_SCHEMA(Coupon, "ai.tambo.tmodeler.communs", TF(code), TF(left))
    TextField code;
    IntField left = IntField().defaults(1);
};

// ---- un modèle par cas qui écrit : aucun cas ne dépend d'un autre
class Owner : public TModel<Owner> {
    TM_SCHEMA(Owner, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Pet : public TModel<Pet> {
    TM_SCHEMA(Pet, "ai.tambo.tmodeler.communs", TF(name), TF(owner))
    TextField name;
    ModelField<Owner> owner;
};

class First : public TModel<First> {
    TM_SCHEMA(First, "ai.tambo.tmodeler.communs", TF(name), TF(price))
    TextField name;
    IntField price = IntField().defaults(0);
};

class Second : public TModel<Second> {
    TM_SCHEMA(Second, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class OldTable : public TModel<OldTable> {
    TM_SCHEMA(OldTable, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Priced : public TModel<Priced> {
    TM_SCHEMA(Priced, "ai.tambo.tmodeler.communs", TF(name), TF(price))
    TextField name;
    IntField price = IntField().defaults(7);
};

class Ruled : public TModel<Ruled> {
    TM_SCHEMA(Ruled, "ai.tambo.tmodeler.communs", TF(age))
    IntField age = IntField().defaults(0).check();
};

class Indexed : public TModel<Indexed> {
    TM_SCHEMA(Indexed, "ai.tambo.tmodeler.communs", TF(name), TF(nick))
    TextField name = TextField().indexed(), nick = TextField().constraint(TF::INDEX);
};

class Quoted : public TModel<Quoted> {
    TM_SCHEMA(Quoted, "ai.tambo.tmodeler.communs", TF(text))
    TextField text = TextField().defaults("L'eau");
};

class Grown : public TModel<Grown> {
    TM_SCHEMA(Grown, "ai.tambo.tmodeler.communs", TF(before), TF(added), TF(count))
    TextField before, added;
    IntField count = IntField().defaults(0);
};

class Memo : public TModel<Memo> {
    TM_SCHEMA(Memo, "ai.tambo.tmodeler.communs", TF(text), TF(number), TF(at))
    TextField text;
    IntField number;
    TimeField at;
};

class Tag : public TModel<Tag> {
    TM_SCHEMA(Tag, "ai.tambo.tmodeler.communs", TF(label))
    TextField label;
};

class Sheet : public TModel<Sheet> {
    TM_SCHEMA(Sheet, "ai.tambo.tmodeler.communs", TF(title), TF(tag))
    TextField title;
    ModelField<Tag> tag;
};

class Agency : public TModel<Agency> {
    TM_SCHEMA(Agency, "ai.tambo.tmodeler.communs", TF(code))
    TextField code = TextField().unique();
};

class Airport : public TModel<Airport> {
    TM_SCHEMA(Airport, "ai.tambo.tmodeler.communs", TF(code))
    TextField code = TextField().unique();
};

class Named : public TModel<Named> {
    TM_SCHEMA(Named, "ai.tambo.tmodeler.communs", TF(name), TF(age))
    TextField name = TextField().notNull();
    IntField age;
};

class Offer : public TModel<Offer> {
    TM_SCHEMA(Offer, "ai.tambo.tmodeler.communs", TF(price), TF(currency), TF(start), TF(end))
    IntField price = IntField().defaults(0).check([](auto& v) { return v >= 0; });
    TextField currency = TextField().defaults("XAF").check([](auto& v) { return v == "XAF" || v == "EUR"; });
    TimeField start, end;
};

class Person : public TModel<Person> {
    TM_SCHEMA(Person, "ai.tambo.tmodeler.communs", TF(age))
    IntField age = IntField().check("chk_age", [](auto& v) { return v >= 18; });
};

class Employee : public TModel<Employee> {
    TM_SCHEMA(Employee, "ai.tambo.tmodeler.communs", TF(name), TF(city))
    TextField name, city;
};

class Badge : public TModel<Badge> {
    TM_SCHEMA(Badge, "ai.tambo.tmodeler.communs", TF(code))
    TextField code = TextField().unique();
};

class Company : public TModel<Company> {
    TM_SCHEMA(Company, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Team : public TModel<Team> {
    TM_SCHEMA(Team, "ai.tambo.tmodeler.communs", TF(name), TF(company))
    TextField name;
    ModelField<Company> company = ModelField<Company>().onDelete(TF::CASCADE);
};

class Member : public TModel<Member> {
    TM_SCHEMA(Member, "ai.tambo.tmodeler.communs", TF(name), TF(team))
    TextField name;
    ModelField<Team> team = ModelField<Team>().onDelete(TF::CASCADE);
};

class Service : public TModel<Service> {
    TM_SCHEMA(Service, "ai.tambo.tmodeler.communs", TF(name))
    TextField name;
};

class Worker : public TModel<Worker> {
    TM_SCHEMA(Worker, "ai.tambo.tmodeler.communs", TF(name), TF(service))
    TextField name;
    ModelField<Service> service = ModelField<Service>().onDelete(TF::CASCADE);
};

class Contract : public TModel<Contract> {
    TM_SCHEMA(Contract, "ai.tambo.tmodeler.communs", TF(title), TF(service))
    TextField title;
    ModelField<Service> service = ModelField<Service>().onDelete(TF::SET_NULL);
};

class Lease : public TModel<Lease> {
    TM_SCHEMA(Lease, "ai.tambo.tmodeler.communs", TF(title), TF(service))
    TextField title;
    ModelField<Service> service = ModelField<Service>().onDelete(TF::RESTRICT);
};

} // namespace communs
