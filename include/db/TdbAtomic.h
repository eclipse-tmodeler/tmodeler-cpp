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

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace ai::tambo::tmodeler {

class Tdb;

/**
 * Enregistrement ou suppression refusé : une règle du modèle n'est pas respectée, ou la base ne veut pas de la ligne.
 * Rien n'est gardé de l'opération. [reasons] : une phrase par raison (`Offre.price = -5 : règle price >= 0`).
 */
class TdbRefused : public std::runtime_error {
public:
    explicit TdbRefused(std::vector<std::string> reasons);
    explicit TdbRefused(const std::string& reason) : TdbRefused(std::vector<std::string>{ reason }) {}
    const std::vector<std::string>& reasons() const { return _reasons; }

private:
    std::vector<std::string> _reasons;
};

/**
 * Plusieurs écritures en une seule, tout ou rien : un `save()` écrit l'objet, son état et ses liens en une fois.
 *
 * - [once] ouvre le groupe ; un appel dans un autre rejoint le premier. Chaque base touchée est écrite une seule fois, à la fin.
 * - Une erreur dans le groupe l'annule tout entier, même si le code qui l'a causée la rattrape. [undo] : ce qu'il faut alors remettre en mémoire.
 * - [after] : les abonnés (`onChange`, synchronisation) sont prévenus à la fin, quand tout est vraiment dans la base, et sans verrou.
 * - Un seul groupe à la fois : une écriture venue d'un autre fil attend la fin de celui qui est ouvert.
 */
class TdbAtomic {
public:
    template <class F>
    static auto once(F&& block) { return kept(std::forward<F>(block), [](const std::function<void()>& f) { group(f); }); }
    /** Une écriture : dans le groupe ouvert par ce fil, ou seule. */
    template <class F>
    static auto write(Tdb& db, F&& block) { return kept(std::forward<F>(block), [&](const std::function<void()>& f) { alone(db, f, true); }); }
    /** Comme [write], mais sans jamais attendre : rien si un autre fil est en train d'écrire. */
    static std::optional<bool> writeNow(Tdb& db, const std::function<bool()>& block);

    /** Dans [block], un refus remonte à celui qui l'a ouvert (`onError` de TGate) au lieu d'aller au journal. */
    template <class F>
    static auto strictly(bool on, F&& block) { Strict s(on); return block(); }
    static bool isStrict();
    /** Un refus remonte au groupe ouvert, ou à `onError` s'il y en a un. Sinon, et toujours pour ce qui vient du serveur, il va au journal. */
    static int refused(const TdbRefused& e, bool fromServer = false);

    /** Fait [action] quand le groupe ouvert par ce fil est écrit ; tout de suite s'il n'y en a pas. */
    static void after(std::function<void()> action);
    /** Fait [action] si le groupe ouvert par ce fil est annulé : un objet en mémoire reprend ce qu'il avait avant (sa clé, son état). */
    static void undo(std::function<void()> action);
    /** Vrai si ce fil a un groupe ouvert. */
    static bool isOpen();

private:
    struct Strict { explicit Strict(bool on); ~Strict(); Strict(const Strict&) = delete; Strict& operator=(const Strict&) = delete; bool before; };

    template <class F, class Run>
    static auto kept(F&& block, Run run) {
        using R = std::invoke_result_t<F>;
        if constexpr (std::is_void_v<R>) run([&] { block(); });
        else {
            std::optional<R> r;
            run([&] { r.emplace(block()); });
            return std::move(*r);
        }
    }
    static void group(const std::function<void()>& block);
    static bool alone(Tdb& db, const std::function<void()>& block, bool wait);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::db {
    using ::ai::tambo::tmodeler::TdbRefused;
}
