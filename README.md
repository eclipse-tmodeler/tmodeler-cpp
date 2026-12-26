# TModeler C++

TModeler is a **data engine-oriented framework** for building data-centric applications. It provides a unified development foundation to model, store, observe, synchronize, and process business data in **C++** applications, with support for **desktop**, **client/server**, **Qt/QML**, and **geospatial** use cases.

This repository contains the **official C++ distribution** of the project: data engine, ORM, observation system, filters, joins, aggregations, geospatial support, and UI adapters.

## Framework Vision

TModeler automates three key application development areas:

1. **Data modeling and management** with its `TModel` ORM.
2. **Security** with the `THC` cryptographic toolkit for end-to-end encryption.
3. **Client/server auto-sync** with `TSM`, to synchronize business state across modules and services.

In practice, this helps teams build business-oriented applications faster by relying on a structured, reusable data core.

> This repository mainly focuses on the **C++ layer of the framework**, especially the data engine and the `TModel` ORM.

---

## Framework Building Blocks

### `TModel` - ORM and modeling engine

`TModel` allows you to define typed C++ models and manage persistence, relations, filters, joins, observers, and CRUD operations.

### `THC` - Security and end-to-end encryption

`THC` is the security block of the TModeler ecosystem, designed to protect data and application exchanges with an end-to-end encryption approach.

### `TSM` - Client/server auto-sync

`TSM` complements the framework with automatic synchronization logic between clients, services, and modules to ensure data consistency in distributed architectures.

---

## Main Capabilities of the C++ Version

- Typed models with `TModel<T>` and `TM_SCHEMA(...)`, managed by `Model::tms`
- Filters, sorts, automatic merge of 2 to 5 models, and calculations done by the database
- Rules on fields and models: `check`, `notNull`, `unique`, and `onDelete`
- Flows that load long lists page by page: `TFlow` (one model), `TFlowX` (several models)
- Observers, threads (`TGate`), JSON fields, lists, relations, geometries (`GeoField`)
- Qt/QML adapter: a table or a flow in a QML list

Version 2.0.0 does what TModeler Kotlin does, with the same names. Synchronization, security and AI are extension points: they are off until an engine is plugged in.

---

## Visual Demos

### Geospatial Demo

This demo illustrates how TModeler handles complex road networks, multiple intersections, traffic constraints, and advanced routing scenarios.

![Geospatial Demo](assets/geospatial-demo.png)

### UI MVVM Demo (Qt/QML)

This demo shows how TModeler can be used with an **MVVM** architecture in **Qt/QML** to build responsive interfaces connected to the data engine.

![UI MVVM Demo](assets/ui-qt-qml-demo.png)

---

## Repository Content

- `include/`, `src/`: the library (`#include <TModeler.h>` gives all of it)
- `adapters/`: Qt/QML adapter
- `examples/qt`: a small Qt program that shows everything in one window
- `docs/guide.md`: the complete guide (queries, rules, flows, QML, moving from 1.0.0)
- `tests/`: unit tests, Qt adapter tests, installation test
- `tests-communs/`: test cases shared with the Kotlin version

---

## Prerequisites

- CMake 3.24 or newer
- C++17 or newer
- Git
- SpatiaLite (optional, for geospatial features)

## Installation and CMake Integration

The official project repository is now:

- `https://github.com/eclipse-tmodeler/tmodeler-cpp`

Downloaded by CMake:

```cmake
include(FetchContent)
FetchContent_Declare(TModeler
    GIT_REPOSITORY https://github.com/eclipse-tmodeler/tmodeler-cpp.git
    GIT_TAG v2.0.0)
FetchContent_MakeAvailable(TModeler)

target_link_libraries(app PRIVATE TModeler::TModeler)
```

Installed on the computer:

```bash
cmake -S tmodeler-cpp -B build -DCMAKE_BUILD_TYPE=Release -DTMODELER_BUILD_TESTS=OFF
cmake --build build --config Release
cmake --install build --prefix /opt/tmodeler
```

```cmake
find_package(TModeler 2.0 REQUIRED)            # cmake … -DCMAKE_PREFIX_PATH=/opt/tmodeler
target_link_libraries(app PRIVATE TModeler::TModeler)
```

Always pin a release tag, never `main`. Tested compilers: MinGW 13.1, Visual Studio 2022, GCC 13. The Qt/QML adapter is the `TModeler::TModelerQtAdapter` target. The options (`TMODELER_SYSTEM_SQLITE`…) are in [the guide](docs/guide.md#33-options).

**Coming from 1.0.0?** Models are written as before, but a new local database is needed: read [From 1.0.0 to 2.0.0](docs/guide.md#11-from-100-to-200) first. The tag `v1.0.0` stays as it is.

### Namespaces

All classes live in `ai::tambo::tmodeler`. They are also exposed under the same packages as the Kotlin version of TModeler, so a type has the same path everywhere:

```cpp
using ai::tambo::tmodeler::model::TModel;            // ai.tambo.tmodeler.model.TModel
using ai::tambo::tmodeler::field::common::TextField; // ai.tambo.tmodeler.field.common.TextField
using ai::tambo::tmodeler::modeler::TModeler;        // ai.tambo.tmodeler.modeler.TModeler
using ai::tambo::tmodeler::db::Tdb;                  // ai.tambo.tmodeler.db.Tdb

// or everything at once
using namespace ai::tambo::tmodeler;
```

The macros (`TM_SCHEMA`, `TM_MANAGER`, `TF`, `TM_QML_VM`...) work from any namespace.

### Geospatial Dependencies

- **Windows**: put `mod_spatialite.dll` and the DLLs it needs next to your executable (not part of this repository).
- **Linux**: install SpatiaLite with:

```bash
sudo apt update
sudo apt install spatialite-bin libsqlite3-mod-spatialite
```

---

## Quick Start

`#include <TModeler.h>` gives the whole library. A file that only needs one part compiles faster with that part:
`<model/TModel.h>` to write models, `<scheduler/TFlowX.h>` for a flow.

```cpp
// models.h
#include <TModeler.h>
using namespace ai::tambo::tmodeler;

class Author : public TModel<Author> {
    TM_SCHEMA(Author, "app.books", TF(name), TF(country))      // its name, its package, its fields
    TextField name = TextField().notNull();
    TextField country;
};

class Book : public TModel<Book> {
    TM_SCHEMA(Book, "app.books", TF(title), TF(pages), TF(author))
    TextField title = TextField().notNull();
    IntField pages = IntField().check([](auto& it) { return it >= 1; });
    ModelField<Author> author = ModelField<Author>().onDelete(TF::RESTRICT);
};
```

```cpp
// models.cpp: one line per model, in ONE source file
#include "models.h"
TM_MANAGER(Author)
TM_MANAGER(Book)
```

A field declared in the class but missing from `TM_SCHEMA` stops the program at its first use, with the name of the
class: write it with `TF(...)`, or with `TM_IGNORE(...)` when it must not be stored.

```cpp
// once, when the program starts
TModeler::start().init(Tdb::Builder().type(Tdb::Type::SQLITE).dbDir("data").dbName("books.db").accept("app.books").get());

Author mariama;
mariama.name = "Mariama Bâ";
mariama.country = "Sénégal";
mariama.save();                                                  // creates the row; saved again, it updates it

Book book;
book.title = "Une si longue lettre";
book.pages = 165;
book.author = mariama;
book.save();

const Book same = Book::tms.get(book._id.get());                 // one object, by its local key
std::cout << same.title.get() << ", " << same.author.get().name.get();
for (const Book& b : Book::tms.all()) { /* … */ }
book.del();
```

`save()`, `update()` and `del()` give the number of objects written: 0 means refused. Several objects:
`Tlist<Book> all; all.add(b1); all.add(b2); all.save();`, all of them or none.

---

## Queries: filter, merge, compute

```cpp
// filter, then sort: `+` ascending, `-` descending
Book b;                                                          // b stands for each book in the query
const Tlist<Book> big = Book::tms.with(b).filter(b.pages > 200 && b.title.like("%lettre%")).order(-b.pages);

// a filter alone needs no variable
const Tlist<Book> thick = Book::tms.filter([](auto& b) { return b.pages > 200; });

// two models in one query: TModeler finds the link between them
for (const auto& [b, a] : Book::tms.merge(Author::tms, [](auto& s, auto& b, auto& a) {
         s.order = +b.title; s.size = 25;
         return a.country == "Sénégal";
     }))
    std::cout << b.title.get() << " by " << a.name.get() << "\n";

// computed by the database, without loading the books
const auto pages = Book::tms.calc(Author::tms, [](auto& s, auto& b, auto& a) {
    s.filter = a.country == "Sénégal";
    return b.pages.sum();
}).value();                                                      // empty when there is no book
const std::int64_t many = Book::tms.count([](auto& b) { return b.pages > 200; });
```

A merge without a partner gives an empty object: `a.isNull()`. A link that TModeler cannot choose alone (two links
between the same models) is an error that names them; `s.on = b.author;` chooses.

---

## Rules and refusals

A rule is written on the field (`check`, `notNull`, `unique`, `len`…) or on the model, when it speaks of several fields:

```cpp
Visit::tms.check([](auto& v) { return v.end > v.start; });
Visit::tms.unique([](auto& v) { return v.room && v.day; });       // the two together never repeat
```

An object that breaks a rule is not written, and neither is anything saved with it. The reason goes to the log, or to
the function you give:

```cpp
TGate::dataAwait([](const std::exception& e) { std::cout << e.what(); },       // Book.pages = 0 : règle pages >= 1
                 [] { Book b; b.title = "Empty"; b.pages = 0; b.save(); });
```

---

## Observers

```cpp
Book::tms.onModelChange([](const KeysType& keys) { /* the books that changed */ });
```

---

## Qt/QML

`TViewModel` puts the table of a model in a QML list, `TFlowViewModel` a flow that loads while scrolling. See [the guide](docs/guide.md#8-qml-a-table-in-a-list) and the program in `examples/qt`.

---

## Tests

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

The Qt adapter tests are built when Qt is found (`-DCMAKE_PREFIX_PATH=<Qt>/6.9.0/gcc_64`).

---

## Project Status

This project is actively maintained as part of the Eclipse TModeler initiative.
The C++ module represents the core data engine of the ecosystem.

---

## Unified DSL Contract

`TModeler` is the framework and the developer-facing DSL.

- Application developers build on `TModeler` calls.
- Developers do not need to call `TSM` or `THC` directly in business code.
- `TModel`, `TSM`, and `THC` are core organs of the same environment and execute behind the `TModeler` DSL.

In short: developers focus on business features, while TModeler orchestrates modeling, synchronization, and security.

### Runtime Model

```text
App code
  -> TModeler DSL
     -> Core organs (TModel | TSM | THC)
        -> Local/remote execution services
```

---

## Core, Interfaces, and Advanced Extensions

TModeler follows a practical strategy:

- A functional core that works without mandatory external dependencies.
- Open interfaces for synchronization and cryptography integration.
- Optional advanced derivatives for high-end scenarios.

| Layer | Scope | Status |
|---|---|---|
| `TModel` | Fully defined ORM/modeling layer | Available in current C++ module |
| `TSM` and `THC` (core interfaces) | Internal sync/security organs exposed through TModeler | Included in TModeler architecture |
| `TSM+` and `THC+` | Advanced AI-assisted sync/security capabilities | Optional extensions (outside base OSS runtime) |

This keeps the public framework robust and usable out of the box, while leaving room for advanced enterprise-grade capabilities.

---

## Advanced DSL Vision (Roadmap Preview)

The following examples illustrate the product direction for advanced sync and security operations.

> **Important:** these DSL snippets are currently aligned with KMP-oriented design explorations and roadmap scope. The C++ module does not yet expose the full advanced API shown below.

### Complex Client/Server Auto-Sync Query

```kotlin
fun loadPrivateOnline(channel: Channel, messagers: List<Messager>, result: (Boolean?, Messaging?) -> Unit) {
    if (messagers.size < 2) {
        result(null, null)
        return
    }

    val m1 = messagers[0]
    val m2 = messagers[1]
    val ch1 = channel

    val m = Messaging.tms.lambda
    val mm = MessagingMember.tms.lambda
    val cm = ChannelMessaging.tms.lambda

    MessagingMember.tms.with(mm, m, cm)
        .lazy()
        .merge(mm.messaging + m)
        .merge(m + cm.messaging)
        .filter(m.mType eq MessagingType.PRIVATE)
        .filter(mm.messager into listOf(m2))
        .filter(cm.channel eq ch1)
        .pullAsFlow {
            // stream synced result
        }
}
```

This is the type of complex query TModeler aims to keep simple for app developers, while advanced bridge execution can be handled by `TSM+` where needed.

### Secure DSL Examples

```kotlin
// Encrypt and send privately
content.secure(text)
    .from(alice)
    .to(bob)

// Decrypt as receiver
val clearText = content.unlock()
    .as(bob)
    .verify()
    .read()

// Sign and verify
content.sign(text)
    .by(alice)
    .timestamp()

val isAuth = content.verify()
    .from(alice)
    .signature(msg.signature)
    .check()
```

The objective remains consistent: provide end-to-end security to product teams without requiring deep cryptography expertise in day-to-day business development.

---

## Contributing

See `CONTRIBUTING.md` for development guidelines, build instructions, and contribution workflow, and `CODE_OF_CONDUCT.md` for community rules. To report a vulnerability, see `SECURITY.md`.

## Contact

TAMBO ai — [tamboai.co](https://tamboai.co) — [contact@tamboai.co](mailto:contact@tamboai.co)

---
