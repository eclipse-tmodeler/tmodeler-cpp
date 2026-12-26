/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Livres

ApplicationWindow {
    id: window
    width: 1080; height: 720; visible: true
    title: "TModeler C++ 2.0.0 : essai"
    color: "#f4f5f7"

    readonly property color ink: "#1c2430"
    readonly property color soft: "#667085"
    readonly property color accent: "#1f5fbf"
    property string refused: ""

    AuthorViewModel { id: authors }
    BookViewModel {
        id: books
        onErrorOccurred: message => { window.refused = message; quiet.restart() }
        onCountChanged: window.refused = ""
    }
    Timer { id: quiet; interval: 8000; onTriggered: window.refused = "" }

    component Title: Label { color: window.ink; font.pixelSize: 22; font.bold: true }
    component Hint: Label { color: window.soft; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    component Code: Rectangle {
        property alias text: code.text
        Layout.fillWidth: true; implicitHeight: code.implicitHeight + 20; radius: 8; color: "#1c2430"
        TextEdit { id: code; anchors { fill: parent; margins: 10 } readOnly: true; selectByMouse: true; color: "#d8e2f1"; font.family: "Consolas"; font.pixelSize: 13; wrapMode: TextEdit.Wrap }
    }
    component Action: Button {
        id: action
        property color tone: window.accent
        contentItem: Text { text: action.text; color: action.enabled ? "white" : "#e5e7eb"; font.pixelSize: 14; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { implicitHeight: 38; implicitWidth: 40; radius: 8; color: !action.enabled ? "#9aa5b5" : action.down ? Qt.darker(action.tone, 1.2) : action.tone }
    }
    component Line: Rectangle { width: ListView.view ? ListView.view.width : 0; height: 48; radius: 8; color: "white"; border.color: "#e4e7ec" }

    RowLayout {
        anchors.fill: parent; spacing: 0

        Rectangle {
            Layout.preferredWidth: 210; Layout.fillHeight: true; color: "white"
            ColumnLayout {
                anchors { fill: parent; margins: 14 }
                spacing: 6
                Label { text: "TModeler C++"; color: window.ink; font.pixelSize: 18; font.bold: true }
                Label { text: "programme d'essai"; color: window.soft; font.pixelSize: 13; Layout.bottomMargin: 14 }
                Repeater {
                    model: ["1. Livres", "2. Fusion", "3. Défilement"]
                    delegate: ItemDelegate {
                        id: entry
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        contentItem: Text { text: entry.modelData; color: pages.currentIndex === entry.index ? "white" : window.ink; font.pixelSize: 15; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { implicitHeight: 42; radius: 8; color: pages.currentIndex === entry.index ? window.accent : entry.hovered ? "#eef2f8" : "transparent" }
                        onClicked: pages.currentIndex = index
                    }
                }
                Item { Layout.fillHeight: true }
                Label { text: "La base est ici :\n" + dataDir; color: window.soft; font.pixelSize: 11; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
            }
        }

        StackLayout {
            id: pages
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 20
            currentIndex: { const a = Qt.application.arguments, i = a.indexOf("--page"); return i < 0 ? 0 : Number(a[i + 1]) - 1 }

            // ------------------------------------------------------------ 1. créer, relire, filtrer, une règle qui refuse
            ColumnLayout {
                spacing: 10
                Title { text: "Créer, relire, chercher" }
                Hint { text: "Ajoute un livre, puis essaie avec 0 page : la règle du modèle le refuse et dit pourquoi. Ferme le programme et rouvre-le : tes livres sont encore là." }
                RowLayout {
                    spacing: 8
                    TextField { id: newTitle; Layout.fillWidth: true; placeholderText: "Titre du livre"; font.pixelSize: 14; implicitHeight: 38; onAccepted: add.clicked() }
                    TextField { id: newPages; Layout.preferredWidth: 90; placeholderText: "Pages"; font.pixelSize: 14; implicitHeight: 38; validator: IntValidator { bottom: -9999; top: 99999 } onAccepted: add.clicked() }
                    ComboBox { id: newAuthor; Layout.preferredWidth: 190; model: authors; textRole: "name"; valueRole: "_id"; implicitHeight: 38; font.pixelSize: 14 }
                    Action {
                        id: add; text: "Ajouter"; Layout.preferredWidth: 100
                        onClicked: if (books.create({ title: newTitle.text, pages: Number(newPages.text), author: -newAuthor.currentValue })) { newTitle.clear(); newPages.clear(); newTitle.forceActiveFocus() }
                    }
                }
                Rectangle {
                    visible: window.refused !== ""
                    Layout.fillWidth: true; implicitHeight: 42; radius: 8; color: "#fdecec"; border.color: "#d92d20"
                    Label { anchors { fill: parent; leftMargin: 12; rightMargin: 12 } verticalAlignment: Text.AlignVCenter; text: "Refusé : " + window.refused; color: "#b42318"; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight }
                }
                RowLayout {
                    spacing: 8
                    TextField { Layout.fillWidth: true; placeholderText: "Chercher dans les titres"; font.pixelSize: 14; implicitHeight: 38; onTextChanged: books.search = text }
                    Label { text: "au moins"; color: window.soft; font.pixelSize: 14 }
                    ComboBox { Layout.preferredWidth: 130; implicitHeight: 38; font.pixelSize: 14; model: ["0 page", "200 pages", "250 pages", "500 pages"]; onActivated: books.minPages = parseInt(currentText) }
                    Label { text: list.count + (list.count > 1 ? " livres" : " livre"); color: window.ink; font.pixelSize: 14; font.bold: true }
                }
                ListView {
                    id: list
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6; model: books
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Line {
                        id: row
                        required property var model
                        required property int index
                        RowLayout {
                            anchors { fill: parent; leftMargin: 14; rightMargin: 8 }
                            spacing: 8
                            Label { text: row.model.title; color: window.ink; font.pixelSize: 15; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: row.model.author === undefined ? "" : books.authorOf(row.index); color: window.soft; font.pixelSize: 14 }
                            Action { text: "−"; tone: "#667085"; Layout.preferredWidth: 38; onClicked: books.update(row.index, { pages: row.model.pages - 50 }) }
                            Label { text: row.model.pages + " p."; color: window.ink; font.pixelSize: 14; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 60 }
                            Action { text: "+"; tone: "#667085"; Layout.preferredWidth: 38; onClicked: books.update(row.index, { pages: row.model.pages + 50 }) }
                            Action { text: "Supprimer"; tone: "#b42318"; Layout.preferredWidth: 100; onClicked: books.remove(row.index) }
                        }
                    }
                }
                Code { text: "Book b;\ntms.with(b).filter(b.title.like(\"%\" + search + \"%\") && b.pages >= min).order(-b._id);" }
            }

            // ------------------------------------------------------------ 2. fusionner deux modèles
            ColumnLayout {
                id: merging
                property var rows: []
                function read() { rows = library.booksOf(country.currentText) }
                spacing: 10
                Title { text: "Fusionner deux modèles" }
                Hint { text: "Les livres et leurs auteurs, lus en une seule requête, filtrés par le pays de l'auteur. Le lien entre les deux n'est pas écrit : TModeler le trouve." }
                RowLayout {
                    spacing: 10
                    Label { text: "Pays de l'auteur"; color: window.ink; font.pixelSize: 14 }
                    ComboBox { id: country; Layout.preferredWidth: 180; implicitHeight: 38; font.pixelSize: 14; model: ["Cameroun", "Kenya", "Nigeria", "Sénégal"]; onCurrentTextChanged: merging.read() }
                    Label { text: merging.rows.length + " livre(s), " + library.pagesOf(country.currentText) + " pages en tout"; color: window.ink; font.pixelSize: 14; font.bold: true }
                }
                Connections { target: books; function onRowsInserted() { merging.read() } function onRowsRemoved() { merging.read() } function onDataChanged() { merging.read() } }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6; model: merging.rows
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Line {
                        id: pair
                        required property var modelData
                        RowLayout {
                            anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                            Label { text: pair.modelData.title; color: window.ink; font.pixelSize: 15; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: pair.modelData.author + ", " + pair.modelData.country; color: window.soft; font.pixelSize: 14 }
                            Label { text: pair.modelData.pages + " p."; color: window.ink; font.pixelSize: 14; horizontalAlignment: Text.AlignRight; Layout.preferredWidth: 70 }
                        }
                    }
                }
                Code { text: "Book::tms.merge(Author::tms, [&](auto& s, auto& b, auto& a) { s.order = +b.title; return a.country == country; })\nBook::tms.calc(Author::tms, [&](auto& s, auto& b, auto& a) { s.filter = a.country == country; return b.pages.sum(); })" }
            }

            // ------------------------------------------------------------ 3. faire défiler un TFlowX
            ColumnLayout {
                spacing: 10
                Title { text: "Faire défiler 5 000 prêts" }
                Hint { text: "Chaque ligne réunit trois modèles : le prêt, son livre, l'auteur du livre. Seules 25 lignes sont chargées à la fois ; la suite vient quand on arrive en bas." }
                RowLayout {
                    spacing: 12
                    Label { text: "Chargés : " + flow.count + " sur " + library.loans(); color: window.ink; font.pixelSize: 15; font.bold: true }
                    ProgressBar { Layout.fillWidth: true; from: 0; to: library.loans(); value: flow.count }
                    Action { text: "Aller en bas"; Layout.preferredWidth: 120; onClicked: flow.positionViewAtEnd() }
                }
                ListView {
                    id: flow
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6; model: loans
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Line {
                        id: loan
                        required property var model
                        RowLayout {
                            anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                            Label { text: "n° " + loan.model.number; color: window.accent; font.pixelSize: 14; font.bold: true; Layout.preferredWidth: 80 }
                            Label { text: loan.model.reader; color: window.ink; font.pixelSize: 14; Layout.preferredWidth: 120 }
                            Label { text: loan.model.book ? loan.model.book.title : ""; color: window.ink; font.pixelSize: 15; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label { text: loan.model.author ? loan.model.author.name : ""; color: window.soft; font.pixelSize: 14 }
                        }
                    }
                }
                Code { text: "TFlowX flow(25);\nflow.from(Loan::tms, [](auto& s, auto& l) { s.order = -l.number; }).merge(Book::tms).merge(Author::tms);" }
            }
        }
    }
}
