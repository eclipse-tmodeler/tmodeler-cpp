/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTemporaryDir>

#include "models.h"
#include "viewmodels.hpp"

int autoRun();

int main(int argc, char** argv) {
    const bool alone = argc > 1 && std::string(argv[1]) == "--auto";
    if (alone && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);

    QTemporaryDir passing;
    const QString dir = alone ? passing.path() : QCoreApplication::applicationDirPath() + "/donnees";
    startTModeler(dir.toStdString());
    if (alone) return autoRun();

    // les prêts, du plus récent au plus ancien, avec leur livre et l'auteur du livre : 25 lignes à la fois
    TFlowX flow(25);
    flow.from(Loan::tms, [](auto& s, auto& l) { s.order = -l.number; }).merge(Book::tms).merge(Author::tms);
    TFlowViewModel loans(flow);

    Library library;
    qmlRegisterType<AuthorViewModel>("Livres", 1, 0, "AuthorViewModel");
    qmlRegisterType<BookViewModel>("Livres", 1, 0, "BookViewModel");
    QQuickStyle::setStyle("Basic");
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("loans", &loans);
    engine.rootContext()->setContextProperty("library", &library);
    engine.rootContext()->setContextProperty("dataDir", QDir::toNativeSeparators(dir));
    engine.load(QUrl("qrc:/Main.qml"));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
