# TModeler in C++ with Qt / QML (Linux, Windows)

> Native C++ desktop application: UI in **QML** (Qt 6), data in **TModeler C++**.
> TModeler C++ 2.0.0 does what TModeler Kotlin does, with the same names: only the writing of the language changes.

## Table of contents

1. [Principle](#1-principle)
2. [Environment](#2-environment)
3. [Adding TModeler C++ to a CMake project](#3-adding-tmodeler-c-to-a-cmake-project)
4. [First model: write, save, read](#4-first-model-write-save-read)
5. [Queries: filter, merge, compute](#5-queries-filter-merge-compute)
6. [Rules and refusals](#6-rules-and-refusals)
7. [Threads and flows](#7-threads-and-flows)
8. [QML: a table in a list](#8-qml-a-table-in-a-list)
9. [QML: a flow that loads while scrolling](#9-qml-a-flow-that-loads-while-scrolling)
10. [The example program](#10-the-example-program)
11. [From 1.0.0 to 2.0.0](#11-from-100-to-200)
12. [Troubleshooting](#12-troubleshooting)

---

## 1. Principle

- **TModeler C++** is a C++17 library. It needs nothing but **nlohmann/json**; **SQLite** is compiled into it.
- The **QML** UI talks to TModeler through the **Qt adapter** (`TModelerQtAdapter`, headers only): `TViewModel` puts the
  table of a model in a QML list, `TFlowViewModel` a `TFlowX`. TModeler itself does not depend on Qt.
- One build system: **CMake** (3.24 minimum). Tested compilers: **MinGW 13.1** and **Visual Studio 2022** (Windows),
  **GCC 13** (Linux).

---

## 2. Environment

### 2.1 What to install

| Tool | Tested version | Note |
|---|---|---|
| **Qt** (Qt Online Installer, free open-source account) | **6.9.0** (6.5 minimum) | Components: *Qt 6.9.0 ▸ Desktop* (Linux: `Desktop gcc 64-bit`; Windows: `MinGW 13.1.0 64-bit` or `MSVC 2022 64-bit`) |
| **Qt Creator** | installed by the Qt installer | IDE: open `CMakeLists.txt`, build, run, debug |
| **CMake** | 3.30 (installed by the Qt installer: *Developer and Designer Tools ▸ CMake*) | **3.24 minimum** (required by TModeler C++) |
| **Ninja** | installed by the Qt installer (*Developer and Designer Tools ▸ Ninja*) | build generator |
| **C++ compiler** | Linux: GCC 13 (`build-essential`); Windows: MinGW 13.1.0 64-bit (Qt installer) or Visual Studio 2022 | C++17 or later |
| **Git** | recent | needed by FetchContent |

> The Qt packages of the Linux distributions are often too old (Ubuntu 24.04 ships Qt 6.4): install Qt with the
> **Qt Online Installer** (<https://www.qt.io/download-qt-installer-oss>), not with `apt`.

### 2.2 Linux (native)

```bash
sudo apt update
sudo apt install -y build-essential git libgl1-mesa-dev libxkbcommon-x11-0 libxcb-cursor0
# then: run the Qt Online Installer for Linux (x64) and select
#   Qt 6.9.0 > Desktop gcc 64-bit, Qt Creator, CMake, Ninja
```

### 2.3 Windows: build the Linux app in WSL

If your computer runs Windows, work inside **WSL 2** (Ubuntu): the app is built and run as a real Linux app, and its
window is displayed on the Windows desktop (WSLg, Windows 11 or Windows 10 21H2+).

```powershell
# PowerShell (administrator), then restart the computer
wsl --install -d Ubuntu-24.04
```

Then open **Ubuntu** from the Start menu and follow **2.2 Linux** in this terminal (the Qt Online Installer for Linux
opens in a window). Keep the project **inside the Linux file system** (`~/projects/...`), not under `/mnt/c`: the build
is much faster.

### 2.4 Windows (native, Qt Creator)

The same project also builds on Windows: Qt Online Installer for Windows, components
*Qt 6.9.0 ▸ MinGW 13.1.0 64-bit*, *Developer and Designer Tools ▸ MinGW 13.1.0 64-bit, CMake, Ninja*, and Qt Creator.
With Visual Studio 2022, take *Qt 6.9.0 ▸ MSVC 2022 64-bit* instead of MinGW: never mix the two in one program.

### 2.5 Verification

```bash
cmake --version   # 3.24 or later
ninja --version
g++ --version     # Linux / WSL (Windows: Qt Creator kit "Desktop Qt 6.9.0 MinGW 64-bit")
git --version
```

In Qt Creator: *Edit ▸ Preferences ▸ Kits*: the kit **Desktop Qt 6.9.0** (gcc, MinGW or MSVC, 64-bit) has no red
warning.

---

## 3. Adding TModeler C++ to a CMake project

### 3.1 Downloaded by CMake

```cmake
include(FetchContent)
FetchContent_Declare(TModeler
    GIT_REPOSITORY https://github.com/eclipse-tmodeler/tmodeler-cpp.git
    GIT_TAG v2.0.0)
FetchContent_MakeAvailable(TModeler)

target_link_libraries(app PRIVATE TModeler::TModeler TModeler::TModelerQtAdapter)
```

TModeler brings nlohmann/json by itself: the installed one if CMake finds it, downloaded otherwise.

### 3.2 Installed on the computer

```bash
cmake -S tmodeler-cpp -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix /opt/tmodeler
```

```cmake
find_package(TModeler 2.0 REQUIRED)            # cmake … -DCMAKE_PREFIX_PATH=/opt/tmodeler
target_link_libraries(app PRIVATE TModeler::TModeler TModeler::TModelerQtAdapter)
```

### 3.3 Options

| Option | Default | Meaning |
|---|---|---|
| `TMODELER_SYSTEM_SQLITE` | `OFF` | `ON`: link the SQLite of the system, of vcpkg or of Conan, instead of the one of the repository |
| `TMODELER_BUILD_TESTS` | `ON` only when TModeler is the main project | builds the tests; those of the Qt adapter too when Qt is found |
| `TMODELER_BUILD_EXAMPLES` | `OFF` | builds the example program (Qt) |
| `TMODELER_INSTALL` | `ON` only when TModeler is the main project | the rules of `cmake --install` |

Geometries (`GeoField`) need the SpatiaLite extension at run time. Linux: `sudo apt install libsqlite3-mod-spatialite`.
Windows: put `mod_spatialite.dll` and the DLLs it needs
(<https://www.gaia-gis.it/gaia-sins/>) next to the executable; they are not part of this repository.

---

## 4. First model: write, save, read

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

## 5. Queries: filter, merge, compute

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

## 6. Rules and refusals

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

## 7. Threads and flows

| Call | Where the block runs |
|---|---|
| `TGate::data([] { … })` | on a worker thread, without waiting |
| `TGate::dataAwait([] { … })` | here, now, and returns when it is done |
| `auto n = TGate::dataResult([] { return Book::tms.size(); })` | the same, and gives a value |
| `TGate::main([] { … })` | on the UI thread: with the Qt adapter, the thread of `QCoreApplication` |

One block at a time writes in a database. A long query belongs on a worker thread, its result on the UI thread:

```cpp
TGate::data([this] {
    const auto all = Book::tms.all();
    TGate::main([this, all] { show(all); });
});
```

`TFlow` loads a long list of one model in pages; `TFlowX` does it across several models:

```cpp
TFlowX flow(25);                                                 // 25 rows per load
flow.from(Book::tms, [](auto& s, auto& b) { s.order = -b._id; }).merge(Author::tms);
flow.load([](const TFlowX::Row& row) { std::cout << row.at<Book>(0).title.get() << ", " << row.at<Author>(1).name.get() << "\n"; });
```

---

## 8. QML: a table in a list

```cpp
#include <TVM.hpp>
#include "models.h"

class BookItem : public TItem<Book> {
    Q_OBJECT
    TM_QML_ITEM
};

class BookViewModel : public TViewModel<Book> {
    Q_OBJECT
    TM_QML_VM_COMPLETED(Book, BookItem)
signals:
    TM_QML_SIGNALS                                               // errorOccurred(message), countChanged()
};

qmlRegisterType<BookViewModel>("Books", 1, 0, "BookViewModel");  // in main()
```

```qml
import Books

BookViewModel { id: books; onErrorOccurred: message => notice.text = message }

ListView {
    model: books
    delegate: Text { required property var model; text: model.title + ", " + model.pages + " p." }
}
Button { text: "Add"; onClicked: books.create({ title: "Xala", pages: 0 }) }    // refused: notice says why
```

- Each field has its own name in the delegate: `model.title`, `model._id`. A link is the key of its object: the server
  id, or the local key with a minus sign (`author: -authorKey` to write it).
- The list follows the table by itself, whatever the thread that wrote: only the rows that changed are drawn again, and
  the scroll position stays.
- To show something else than the whole table, write `all()`: the database does the work.

```cpp
class BookViewModel : public TViewModel<Book> {
    Q_OBJECT
    TM_QML_VM(Book, BookItem)
    Tlist<Book> all() override { Book b; return tms.with(b).filter(b.pages > 200).order(-b._id); }
};
```

| From QML | Effect |
|---|---|
| `create({…})`, `update(row, {…})`, `remove(row)` | write; `false` and `errorOccurred` when it is refused |
| `data(row)`, `field(row, "title")`, `get(row)` | read a row: all its fields, one field, an object that follows its row |
| `count()`, `isEmpty()`, `indexOf(_id)` | where things are |
| `filter("pages", 254)`, `loadMore(offset, limit)`, `refresh()` | narrow what is shown, then show everything again |

`all()` is read again at each change: for a very long list, use a flow.

---

## 9. QML: a flow that loads while scrolling

```cpp
#include <TFlowViewModel.hpp>

TFlowX flow(25);
flow.from(Loan::tms, [](auto& s, auto& l) { s.order = -l.number; }).merge(Book::tms).merge(Author::tms);
TFlowViewModel loans(flow);
engine.rootContext()->setContextProperty("loans", &loans);
```

```qml
ListView { model: loans; delegate: Text { required property var model; text: model.number + " " + model.book.title + ", " + model.author.name } }
```

The list asks for the next 25 rows when the last one appears. In a row, each model has its name, with a small first letter
(`model.book`), and the fields of the first model are also there directly (`model.number`). A model without an object on
that row is `null`.

---

## 10. The example program

`examples/qt` puts all this in one window: create a book, be refused with 0 page, search, merge books and authors, scroll
5,000 loans.

```bash
cmake -S examples/qt -B build-qt -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Qt/6.9.0/gcc_64
cmake --build build-qt
./build-qt/tm_example_qt            # --auto: the same steps without a window, for a build server
```

---

## 11. From 1.0.0 to 2.0.0

Models do not change: `TM_SCHEMA`, `TF`, `TM_MANAGER`, `ModelField`, `ListField` are written as before, and so are `all`,
`get`, `getById`, `getByKey`, `filter`, `save`, `update`, `del` and `onModelChange`. Every `#include` of 1.0.0 still exists.

**Before building**

1. Take `v2.0.0` instead of `v1.0.0` in `CMakeLists.txt`.
2. **Start with a new local database** (another `dbName`): the links written by 1.0.0 cannot be read back.
3. Remove what worked around 1.0.0, in particular a patched copy of a TModeler source file.

**What the compiler tells you**

| 1.0.0 | 2.0.0 |
|---|---|
| A key is an `int` | It is a `std::int64_t`: a list of keys is a `KeysType`, and `QVariant` needs a `qint64` |
| `std::any_cast<std::string>(&value)` on `const auto value = field.getValue();` | The value is a `Tany`: `std::get_if<std::string>(&value)`, or simply `field.get()` |
| `value.has_value()` | `field.exists()` |
| `onModelChange([](std::vector<int> keys) { … })` | `onModelChange([](const KeysType& keys) { … })` |
| `field.IntFieldBase<ModelField<X>>::set(0)` for "no link" | `field = nullptr`, or nothing at all |
| A model that overrides `clazz3()` | Remove that function: the package written in `TM_SCHEMA` is enough. |
| `map["id"] = book._id.get();` on Linux | `map["id"] = qint64(book._id.get());` |
| `TModeler::stop()`, `TMClass`, `TVirtualModel` (the class) | Removed |

**What it does not tell you: search for it**

`const std::any value = field.getValue();` still compiles, but each `std::any_cast<std::string>`, `<int>` or `<bool>` that
follows now finds nothing, **without a message**. Read the field itself:

```cpp
QString text(const TextField& field) { return QString::fromStdString(field.get()); }    // "" when there is no value
```

Also remove these two workarounds; nothing warns about them:

- **Doubling the apostrophes yourself** (`text.replace("'", "''")`): the text would now be saved with two of them.
- `PRAGMA foreign_keys = ON`: every save would be refused. TModeler applies `onDelete` itself.

**What works now**

- Reading a field that was never filled gives `""`, `0` or `false`; `exists()` says whether there is a value.
- A text with an apostrophe, a point or an `@` is saved and found; numbers above 2 billion are kept.
- `post.author.ref()` still gives the local key of the linked object, the one to compare with `author._id`. `dep()` gives
  the key as stored: positive for the server's id, negative for a local key.
- `getById(id)` looks for the id given by the **server**; `get(key)` and `getByKey(key)` for the **local** key. An object
  that never went to the server is found only by its local key.

---

## 12. Troubleshooting

| Symptom | Fix |
|---|---|
| `Could not find a package configuration file provided by "Qt6"` | Set `CMAKE_PREFIX_PATH` to the Qt kit folder (`.../6.9.0/gcc_64`, `.../6.9.0/mingw_64`…), or pick the Qt 6.9.0 kit in Qt Creator |
| `CMake 3.24 or higher is required` | Use the CMake installed by the Qt installer (or a recent CMake), not an old system one |
| `Qt 6.5 is required` | The Qt of the distribution is too old: install Qt 6.9.0 with the Qt Online Installer |
| FetchContent fails (`git clone ... failed`) | Check Internet access and that `git --version` works in the same terminal |
| `undefined reference to Book::tms` | `TM_MANAGER(Book)` is missing: once per model, in one `.cpp` |
| The program stops and names a field | The field is not in the `TM_SCHEMA` of its class: add `TF(field)`, or `TM_IGNORE(field)` |
| `could not connect to display` / `xcb` plugin error (WSL) | Update WSL (`wsl --update` in PowerShell), then `sudo apt install libxkbcommon-x11-0 libxcb-cursor0` |
