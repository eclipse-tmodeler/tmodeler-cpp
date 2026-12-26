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

#include <vector>

#include "../TmsGb.h"

namespace ai::tambo::tmodeler {

/**
 * Copie brute d'une table vers une ou plusieurs tables de même schéma (`Media` → `GoMedia`, `ChatMedia`). Les cibles sont vidées, puis
 * reçoivent les lignes telles quelles : mêmes ids, mêmes liens. Aucun objet n'est créé, aucun abonné n'est prévenu.
 *
 *     TMirror::from(Media::tms).to(GoMedia::tms, ChatMedia::tms);
 *     TMirror::options().withFiles().from(Media::tms).to(GoMedia::tms);
 *     mirror(Media::tms, GoMedia::tms, ChatMedia::tms);
 *
 * Une copie impossible lève une erreur, et la cible garde alors ce qu'elle avait.
 */
class TMirror {
public:
    class Source;

    class Options {
    public:
        /** Copie aussi les fichiers que citent les lignes, du dossier média d'une base à celui de l'autre ; un fichier déjà là reste. */
        Options& withFiles(bool enabled = true) { _files = enabled; return *this; }
        /** Le nombre de lignes lues à la fois. */
        Options& pageSize(int size) { _page = size < 1 ? 1 : size; return *this; }
        Source from(const TmsGb& source) const;

    private:
        friend class TMirror;
        bool _files = false;
        int _page = 500;
    };

    class Source {
    public:
        /** Rend le nombre de lignes de la source, copiées dans chaque cible. */
        template <class... Targets>
        int to(const Targets&... targets) const { return all({ static_cast<const TmsGb*>(&targets)... }); }

    private:
        friend class Options;
        Source(const TmsGb& source, Options options) : _source(source), _options(options) {}
        int all(const std::vector<const TmsGb*>& targets) const;
        TmsGb _source;
        Options _options;
    };

    static Options options() { return {}; }
    static Source from(const TmsGb& source) { return Options().from(source); }

private:
    static int copy(const TmsGb& from, const TmsGb& to, const Options& options);
};

template <class... Targets>
int mirror(const TmsGb& source, const Targets&... targets) { return TMirror::from(source).to(targets...); }

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::ms::ext {
    using ::ai::tambo::tmodeler::mirror;
    using ::ai::tambo::tmodeler::TMirror;
}
