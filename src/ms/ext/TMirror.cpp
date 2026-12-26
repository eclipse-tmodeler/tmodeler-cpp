/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "ms/ext/TMirror.h"

#include <stdexcept>

#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "field/media/utils/TFile.h"

namespace ai::tambo::tmodeler {

namespace {

std::vector<std::string> schema(const TmsGb& tms) {
    std::vector<std::string> r;
    for (const TtableField& f : tms.tableFields()) r.push_back(f.toScript());
    return r;
}

/** Les fichiers que citent ces lignes : une colonne de fichier contient un chemin relatif au dossier média de sa base. */
void copyFiles(const Tdb& from, const Tdb& to, const std::vector<std::size_t>& columns, const std::vector<std::vector<Tany>>& rows) {
    for (const auto& row : rows)
        for (const std::size_t c : columns) {
            const std::string path = cellText(row[c]);
            if (path.empty()) continue;
            const TFile file(from.mediaDir + "/" + path), copy(to.mediaDir + "/" + path);
            if (!file.exists() || copy.exists()) continue;
            copy.parent().mkdirs();
            file.copyTo(copy);
        }
}

} // namespace

TMirror::Source TMirror::Options::from(const TmsGb& source) const { return { source, *this }; }

int TMirror::Source::all(const std::vector<const TmsGb*>& targets) const {
    int n = 0;
    for (const TmsGb* t : targets) n = copy(_source, *t, _options);
    return n;
}

int TMirror::copy(const TmsGb& from, const TmsGb& to, const Options& options) {
    const std::shared_ptr<Tdb> source = from.db(), target = to.db();
    const std::string &a = from.name(), &b = to.name(), both = " (" + a + " -> " + b + ")";
    if (a == b && source == target) throw std::invalid_argument("TMirror: source et cible identiques (" + a + ")");
    if (!from.ready() || !to.ready()) throw std::invalid_argument("TMirror: table absente" + both);
    if (schema(from) != schema(to)) throw std::invalid_argument("TMirror: schémas différents" + both);

    Tbatch batch;
    std::string names, read, put;
    std::vector<std::size_t> files;
    std::size_t key = 0;
    for (const Tattr& f : from.modelClass()->getAttrs()) {
        const std::string comma = names.empty() ? "" : ", ";
        if (f.name == "_id") key = batch.columns.size();
        if (options._files && f.model().isMedia() && source->mediaDir != target->mediaDir) files.push_back(batch.columns.size());
        batch.columns.push_back({ f.name, f.model().toSql() });
        names += comma + f.name;
        read += comma + f.model().fromSql(f.name);
    }
    /** Lit la page de [db] qui suit la clé [after] ; les lignes arrivent dans [batch]. */
    const auto page = [&](Tdb& db, const std::string& table, const Tany& after) {
        batch.rows.clear();
        return db.executeQuery("SELECT " + read + " FROM " + table + " WHERE _id > ? ORDER BY _id LIMIT ?", { after, Tany(static_cast<std::int64_t>(options._page)) }, [&](const Trow& row) {
            std::vector<Tany> cells;
            for (int i = 0; i < row.size(); i++) cells.push_back(row.cell(i));
            batch.rows.push_back(std::move(cells));
        });
    };
    const auto pages = [&](const std::function<void()>& each) {
        Tany after(std::numeric_limits<std::int64_t>::min());
        do {
            if (!page(*source, a, after)) throw std::runtime_error("TMirror: lecture impossible (" + a + " : " + source->lastError() + ")");
            if (batch.rows.empty()) return;
            each();
            after = batch.rows.back()[key];
        } while (static_cast<int>(batch.rows.size()) == options._page);
    };

    return TdbAtomic::once([&] {                             // une seule écriture sur le disque ; en cas d'erreur, la cible garde ses lignes
        if (!target->executeSQL("DELETE FROM " + b)) throw std::runtime_error("TMirror: nettoyage impossible (" + b + ")");
        if (source == target) {
            if (!target->executeSQL("INSERT INTO " + b + " (" + names + ") SELECT " + names + " FROM " + a)) throw std::runtime_error("TMirror: copie impossible" + both);
            return target->tableSize(b);                    // le même dossier média : les fichiers y sont déjà
        }
        int n = 0;
        pages([&] {
            if (!target->executeInserts(b, batch)) throw std::runtime_error("TMirror: écriture impossible (" + b + " : " + target->lastError() + ")");
            if (!files.empty()) copyFiles(*source, *target, files, batch.rows);
            n += static_cast<int>(batch.rows.size());
        });
        return n;
    });
}

} // namespace ai::tambo::tmodeler
