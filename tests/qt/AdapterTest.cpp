/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <QAbstractItemModelTester>
#include <QGuiApplication>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>

#include <gtest/gtest.h>

#include <TVM.hpp>
#include <TFlowViewModel.hpp>
#include "support/TestApp.h"

using namespace essais;

/*
 * L'adaptateur Qt : la table d'un modèle, et un TFlowX, dans une liste QML. Chaque liste est suivie par `QAbstractItemModelTester`,
 * qui arrête l'essai si elle annonce autre chose que ce qu'elle fait.
 */

class AuthorItem : public TItem<Author> {
    Q_OBJECT
    TM_QML_ITEM
};

class AuthorViewModel : public TViewModel<Author> {
    Q_OBJECT
    TM_QML_VM(Author, AuthorItem)
};

class ClinicItem : public TItem<Clinic> {
    Q_OBJECT
    TM_QML_ITEM
};

class ClinicViewModel : public TViewModel<Clinic> {
    Q_OBJECT
    TM_QML_VM_COMPLETED(Clinic, ClinicItem)
signals:
    TM_QML_SIGNALS
};

/** Celle-ci dit elle-même ce qu'elle montre. */
class ActiveAuthors : public TViewModel<Author> {
    Q_OBJECT
    TM_QML_VM(Author, AuthorItem)
    Tlist<Author> all() override { Author a; return tms.with(a).filter(a.active == true).order(-a.age); }
};

namespace {

/** Laisse vivre la boucle de Qt jusqu'à ce que la condition soit vraie, 10 secondes au plus. */
template <class F>
bool untilQt(F&& condition) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > end) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return true;
}

/** Ce qu'une liste a annoncé. */
struct Seen {
    int inserted = 0, removed = 0, changed = 0, reset = 0;
    explicit Seen(QAbstractItemModel& m) {
        QObject::connect(&m, &QAbstractItemModel::rowsInserted, &m, [this](const QModelIndex&, int a, int b) { inserted += b - a + 1; });
        QObject::connect(&m, &QAbstractItemModel::rowsRemoved, &m, [this](const QModelIndex&, int a, int b) { removed += b - a + 1; });
        QObject::connect(&m, &QAbstractItemModel::dataChanged, &m, [this](const QModelIndex& a, const QModelIndex& b) { changed += b.row() - a.row() + 1; });
        QObject::connect(&m, &QAbstractItemModel::modelReset, &m, [this] { reset++; });
    }
};

QVariant shown(const QAbstractItemModel& m, int row, const char* role) { return m.data(m.index(row, 0), m.roleNames().key(role)); }

QStringList names(const QAbstractItemModel& m) {
    QStringList r;
    for (int i = 0; i < m.rowCount(); i++) r << shown(m, i, "name").toString();
    return r;
}

/** Fait [block] sur un fil de travail, comme une application, et laisse Qt lire tout ce qui a été annoncé. */
template <class F>
void worker(F block) {
    std::atomic<bool> done{ false };
    TGate::data([&] { block(); done = true; });
    EXPECT_TRUE(untilQt([&] { return done.load(); }));
    QCoreApplication::processEvents();
}

} // namespace

class AdapterTest : public TModelerTest {};

TEST_F(AdapterTest, uneTableDansUneListe) {
    inData([] { author("Alice", 30, 4.5).save(); author("Bob", 25, 3.0, false).save(); });
    AuthorViewModel vm;
    QAbstractItemModelTester tester(&vm, QAbstractItemModelTester::FailureReportingMode::Fatal);
    EXPECT_EQ(vm.count(), 2);
    EXPECT_EQ(names(vm), (QStringList{ "Alice", "Bob" }));
    EXPECT_EQ(shown(vm, 0, "age"), QVariant(30));
    EXPECT_EQ(shown(vm, 0, "rating"), QVariant(4.5));
    EXPECT_EQ(shown(vm, 1, "active"), QVariant(false)) << "un booléen reste un booléen en QML";
    EXPECT_FALSE(shown(vm, 0, "id").isValid()) << "un champ vide vaut `undefined`";
    EXPECT_EQ(vm.data(0).value("name"), QVariant("Alice"));
    EXPECT_EQ(vm.field(1, "name"), QVariant("Bob"));
    EXPECT_FALSE(vm.field(7, "name").isValid());
    EXPECT_FALSE(vm.field(0, "inconnu").isValid());
}

TEST_F(AdapterTest, elleSuitCeQueFaitUnAutreFil) {
    inData([] { for (const char* n : { "Alice", "Bob", "Carol", "Dave" }) author(n).save(); });
    AuthorViewModel vm;
    QAbstractItemModelTester tester(&vm, QAbstractItemModelTester::FailureReportingMode::Fatal);
    ASSERT_EQ(vm.count(), 4);
    Seen seen(vm);

    worker([] { author("Eve").save(); author("Frank").save(); });
    EXPECT_EQ(vm.count(), 6);
    EXPECT_EQ(seen.inserted, 2);

    seen.changed = 0;
    worker([] { Author a = Author::tms.filter([](auto& x) { return x.name == "Bob"; }).first(); a.name = "Bobby"; a.save(); });
    EXPECT_TRUE(names(vm).contains("Bobby"));
    EXPECT_EQ(seen.changed, 1) << "une seule ligne à redessiner";

    worker([] { Author::tms.filter([](auto& x) { return x.name == "Carol"; }).first().del(); });
    EXPECT_EQ(vm.count(), 5);
    EXPECT_EQ(seen.removed, 1);
    EXPECT_EQ(names(vm), (QStringList{ "Alice", "Bobby", "Dave", "Eve", "Frank" }));
    EXPECT_EQ(seen.reset, 0) << "la liste ne repart jamais du début";
    EXPECT_EQ(seen.inserted, 2);
}

TEST_F(AdapterTest, desChangementsRapprochesNeLaRelisentPasChaqueFois) {
    AuthorViewModel vm;
    ASSERT_EQ(vm.count(), 0);
    Seen seen(vm);
    int times = 0;
    QObject::connect(&vm, &QAbstractItemModel::rowsInserted, &vm, [&] { times++; });
    TGate::dataAwait([] { for (int i = 0; i < 200; i++) author("a" + std::to_string(i)).save(); });
    ASSERT_TRUE(untilQt([&] { return vm.count() == 200; }));
    EXPECT_EQ(times, 1) << "200 écritures avant que l'écran soit libre : une seule lecture";
    EXPECT_EQ(seen.inserted, 200);
}

TEST_F(AdapterTest, ecrireDepuisQmlEtSavoirPourquoiCestRefuse) {
    ClinicViewModel vm;
    QAbstractItemModelTester tester(&vm, QAbstractItemModelTester::FailureReportingMode::Fatal);
    QStringList why;
    int counted = 0;
    QObject::connect(&vm, &ClinicViewModel::errorOccurred, &vm, [&](const QString& m) { why << m; });
    QObject::connect(&vm, &ClinicViewModel::countChanged, &vm, [&] { counted++; });

    EXPECT_TRUE(vm.create({ { "name", "Nord" }, { "beds", 40 } }));
    ASSERT_TRUE(untilQt([&] { return vm.count() == 1; }));
    EXPECT_EQ(counted, 1);
    EXPECT_TRUE(vm.update(0, { { "beds", 45 } }));
    ASSERT_TRUE(untilQt([&] { return shown(vm, 0, "beds") == QVariant(45); }));
    EXPECT_EQ(shown(vm, 0, "name"), QVariant("Nord")) << "seul le champ donné a changé";
    EXPECT_TRUE(why.isEmpty());

    EXPECT_FALSE(vm.create({ { "name", "Sud" }, { "beds", 0 } }));
    ASSERT_EQ(why.size(), 1);
    EXPECT_EQ(why[0], "Clinic.beds = 0 : règle beds >= 1");
    EXPECT_FALSE(vm.update(0, { { "beds", -3 } }));
    EXPECT_EQ(why.last(), "Clinic.beds = -3 : règle beds >= 1");
    EXPECT_EQ(shown(vm, 0, "beds"), QVariant(45)) << "la ligne garde ce qui est vraiment enregistré";
    EXPECT_FALSE(vm.remove(4));
    EXPECT_EQ(why.last(), "pas de ligne 4 : la liste en a 1");

    EXPECT_TRUE(vm.remove(0));
    ASSERT_TRUE(untilQt([&] { return vm.isEmpty(); }));
    EXPECT_EQ(inData([] { return Clinic::tms.size(); }), 0);
}

TEST_F(AdapterTest, choisirCeQuElleMontre) {
    seedAuthors();
    AuthorViewModel vm;
    QAbstractItemModelTester tester(&vm, QAbstractItemModelTester::FailureReportingMode::Fatal);
    vm.filter("age", 30);
    EXPECT_EQ(names(vm), (QStringList{ "Alice", "Frank" }));
    vm.filter("name", "Frank");
    EXPECT_EQ(names(vm), (QStringList{ "Frank" })) << "les filtres s'ajoutent";
    worker([] {
        Author a = author("Frank", 30);
        a.email = "autre@example.com";
        a.save();
        author("Gil", 30).save();
    });
    EXPECT_EQ(names(vm), (QStringList{ "Frank", "Frank" })) << "un filtre reste quand la table change";
    vm.refresh();
    EXPECT_EQ(vm.count(), 8);
    vm.loadMore(1, 3);
    EXPECT_EQ(names(vm), (QStringList{ "Bob", "Carol", "Dave" }));
    vm.loadMore(7, 10);
    EXPECT_EQ(vm.count(), 1);
    vm.loadMore(50, 10);
    EXPECT_TRUE(vm.isEmpty());

    ActiveAuthors active;
    QAbstractItemModelTester other(&active, QAbstractItemModelTester::FailureReportingMode::Fatal);
    EXPECT_EQ(active.count(), 7) << "tous, sauf Dave";
    EXPECT_EQ(names(active).first(), "Carol") << "du plus âgé au plus jeune";
    worker([] { author("Zoé", 90).save(); });
    EXPECT_EQ(active.count(), 8);
    EXPECT_EQ(names(active).first(), "Zoé") << "elle arrive à sa place, pas à la fin";
}

TEST_F(AdapterTest, uneLigneTenueParQmlSuitSonObjet) {
    inData([] { for (const char* n : { "Alice", "Bob", "Carol" }) author(n).save(); });
    AuthorViewModel vm;
    const std::unique_ptr<QObject> held(vm.get(1));
    auto* bob = dynamic_cast<AuthorItem*>(held.get());
    ASSERT_NE(bob, nullptr);
    EXPECT_EQ(bob->property("data").toMap().value("name"), QVariant("Bob"));
    worker([] { Author::tms.filter([](auto& x) { return x.name == "Alice"; }).first().del(); });
    EXPECT_EQ(vm.count(), 2);
    EXPECT_EQ(bob->get().value("name"), QVariant("Bob")) << "il est passé en première ligne";
    bob->setProperty("data", QVariantMap{ { "name", "Bobby" } });
    ASSERT_TRUE(untilQt([&] { return names(vm) == QStringList({ "Bobby", "Carol" }); }));
    EXPECT_EQ(vm.get(9), nullptr);
}

TEST_F(AdapterTest, uneListeFermeePendantQuOnEcritNeGeneRien) {
    std::atomic<bool> go{ true }, over{ false };
    std::vector<Author> all;                                 // toujours les mêmes : la table ne grossit pas pendant l'essai
    for (int i = 0; i < 100; i++) all.push_back(author("x" + std::to_string(i)));
    TGate::back([&] {
        for (int i = 0; go; i++) TGate::dataAwait([&] { all[i % 100].name = "y" + std::to_string(i); all[i % 100].save(); });
        over = true;
    });
    for (int i = 0; i < 40; i++) {
        AuthorViewModel vm;
        vm.count();
        QCoreApplication::processEvents();
    }
    go = false;
    ASSERT_TRUE(untilQt([&] { return over.load(); }));
    QCoreApplication::processEvents();
}

TEST_F(AdapterTest, leFilDeLEcranEstCeluiDeQt) {
    QThread* here = nullptr;
    QThread* back = nullptr;
    TGate::back([&] {
        back = QThread::currentThread();
        TGate::main([&] { here = QThread::currentThread(); });
    });
    ASSERT_TRUE(untilQt([&] { return here != nullptr; }));
    EXPECT_EQ(here, QCoreApplication::instance()->thread());
    EXPECT_NE(back, here);
    bool now = false;
    TGate::main([&] { now = true; });
    EXPECT_TRUE(now) << "déjà sur le fil de l'écran : tout de suite";
}

TEST_F(AdapterTest, unTFlowXSeRemplitEnDefilantDansUneVraieListeQml) {
    inData([] {
        const Author alice = [] { Author a = author("Alice"); a.save(); return a; }(), bob = [] { Author a = author("Bob"); a.save(); return a; }();
        for (int i = 1; i <= 60; i++) book("L" + std::to_string(i), i, Status::PUBLISHED, i % 3 == 0 ? nullptr : (i % 2 ? &alice : &bob)).save();
    });
    TFlowX flow(10);
    flow.from(Book::tms, [](auto& s, auto& b) { s.order = -b._id; }).merge(Author::tms);
    TFlowViewModel books(flow);
    QAbstractItemModelTester tester(&books, QAbstractItemModelTester::FailureReportingMode::Fatal);

    QQuickView view;
    view.resize(200, 200);
    view.rootContext()->setContextProperty("books", &books);
    QQmlComponent component(view.engine());
    component.setData(R"(
        import QtQuick
        ListView {
            width: 200; height: 200; model: books; cacheBuffer: 0
            delegate: Text { required property var model; objectName: "ligne" + model.index; height: 20
                             text: model.title + " " + model.pages + " " + (model.author ? model.author.name : "sans auteur") + " " + model.book.title } }
    )", QUrl());
    ASSERT_TRUE(component.isReady()) << component.errorString().toStdString();
    auto* list = qobject_cast<QQuickItem*>(component.create(view.rootContext()));
    ASSERT_NE(list, nullptr);
    view.setContent(QUrl(), &component, list);
    view.show();
    const auto line = [&](int i) -> QString {
        list->setProperty("currentIndex", i);
        QMetaObject::invokeMethod(list, "forceLayout");
        const auto* item = list->property("currentItem").value<QQuickItem*>();
        return item ? item->property("text").toString() : QString();
    };
    ASSERT_TRUE(untilQt([&] { return list->property("count").toInt() >= 10; }));
    EXPECT_EQ(line(0), "L60 60 sans auteur L60");
    EXPECT_EQ(line(1), "L59 59 Alice L59");
    EXPECT_EQ(line(2), "L58 58 Bob L58");
    EXPECT_LT(books.rowCount(), 60) << "rien n'est chargé d'avance";
    for (int turn = 0; turn < 60 && books.rowCount() < 60; turn++) {
        QMetaObject::invokeMethod(list, "positionViewAtEnd");
        const int before = books.rowCount();
        ASSERT_TRUE(untilQt([&] { return books.rowCount() > before; })) << "arrivé en bas, la suite n'est pas venue : " << before;
    }
    EXPECT_EQ(books.rowCount(), 60);
    EXPECT_EQ(line(59), "L1 1 Alice L1");
    ASSERT_TRUE(untilQt([&] { return !books.canFetchMore(QModelIndex()) || !flow.isLoading.value(); }));

    // une ligne retirée du flux quitte la liste ; les autres ne bougent pas
    Seen seen(books);
    flow.remove(books.rows()[3].root<Book>()._id.get());
    ASSERT_TRUE(untilQt([&] { return books.rowCount() == 59; }));
    EXPECT_EQ(seen.removed, 1);
    EXPECT_EQ(seen.reset + seen.inserted + seen.changed, 0);
}

int main(int argc, char** argv) {
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    if (!qEnvironmentVariableIsSet("QT_QUICK_BACKEND")) qputenv("QT_QUICK_BACKEND", "software");
    ::testing::InitGoogleTest(&argc, argv);
    QGuiApplication app(argc, argv);
    return RUN_ALL_TESTS();
}

#include "AdapterTest.moc"
