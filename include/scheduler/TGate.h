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

#include <exception>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "RW.h"

namespace ai::tambo::tmodeler {

class TApp;
class Tdb;
class TmsGb;

/**
 * Exécuter du code au bon endroit. Tout ce qui touche aux données passe par `TGate::data`, jamais par le fil de l'écran.
 *
 * - `TGate::data([] { … });` : sur un fil de travail, sans attendre (le cas normal) ;
 * - `TGate::dataAwait([] { … });` : tout de suite, sur ce fil, et rend la main quand c'est fini ;
 * - `int n = TGate::dataResult([] { return Product::tms.size(); });` : pareil, et rend une valeur ;
 * - `TGate::back(…)`, `TGate::main(…)` : du code qui ne touche pas aux données, sur un fil de travail ou sur celui de l'écran.
 *
 * Un seul bloc à la fois par base. Avant le bloc, dans n'importe quel ordre : les modèles, bases ou applications concernés
 * (`Product::tms`, un `Tdb`, un `TApp`, `TGate::dbName("boutique")` ; sans rien, la première base), `RW::READ` pour lire à
 * plusieurs, une fonction qui reçoit l'erreur (`[](const std::exception& e) { … }`), et pour `dataResult` la valeur à rendre
 * en cas d'erreur.
 */
class TGate {
public:
    /** Une base, par son nom. */
    struct dbName {
        explicit dbName(std::string v) : value(std::move(v)) {}
        std::string value;
    };

private:
    template <class F> static constexpr bool isBlock = std::is_invocable_v<std::decay_t<F>&>;
    template <class F> static constexpr bool isOnError = !isBlock<F> && std::is_invocable_v<std::decay_t<F>&, const std::exception&>;

    template <class T> static constexpr bool isOption = std::is_same_v<T, RW> || std::is_same_v<T, dbName> || std::is_base_of_v<TmsGb, T> || std::is_base_of_v<Tdb, T> || std::is_base_of_v<TApp, T>;

    /** Le type du bloc, parmi ces arguments. */
    template <class F> struct Same { using type = F; };
    template <class... A> struct Work { using type = void; };
    template <class F, class... A> struct Work<F, A...> { using type = typename std::conditional_t<isBlock<F>, Same<F>, Work<A...>>::type; };

public:
    using Block = std::function<void()>;
    using OnError = std::function<void(const std::exception&)>;

    template <class... A>
    static void data(A&&... args) {
        Call c;
        (c.take(std::forward<A>(args)), ...);
        launch(std::move(c));
    }

    template <class... A>
    static void dataAwait(A&&... args) {
        Call c;
        (c.take(std::forward<A>(args)), ...);
        run(c);
    }

    template <class... A>
    static auto dataResult(A&&... args) {
        using R = std::decay_t<std::invoke_result_t<std::decay_t<typename Work<A...>::type>&>>;
        Call c;
        std::optional<R> done, otherwise;
        (answer<R>(c, done, otherwise, std::forward<A>(args)), ...);
        if (otherwise) c.onError = [](const std::exception&) {};
        run(c);
        return done ? R(std::move(*done)) : R(std::move(*otherwise));
    }

    static void back(Block block, OnError onError = nullptr);
    static void backAwait(const Block& block, const OnError& onError = nullptr);
    static void main(Block block, OnError onError = nullptr);
    /** Attend que le fil de l'écran l'ait fait. */
    static void mainAwait(const Block& block, const OnError& onError = nullptr);

private:
    /** Ce qu'on a demandé : quelles bases, comment, et quoi faire. */
    struct Call {
        std::vector<std::function<std::string()>> bases;
        RW rw = RW::WRITE;
        OnError onError;
        Block block;

        template <class T>
        void take(T&& v) {
            using D = std::decay_t<T>;
            if constexpr (std::is_same_v<D, RW>) rw = v;
            else if constexpr (std::is_same_v<D, dbName>) add(v.value);
            else if constexpr (std::is_same_v<D, std::nullptr_t>) {}
            else if constexpr (isBlock<T>) block = std::forward<T>(v);
            else if constexpr (isOnError<T>) onError = std::forward<T>(v);
            else add(v);
        }

    private:
        void add(std::string name);
        void add(const TmsGb& tms);
        void add(const Tdb& db);
        void add(const TApp& app);
    };

    template <class R, class T>
    static void answer(Call& c, std::optional<R>& done, std::optional<R>& otherwise, T&& v) {
        using D = std::decay_t<T>;
        if constexpr (isBlock<T>) c.block = [&done, f = D(std::forward<T>(v))]() mutable { done.emplace(f()); };
        else if constexpr (isOnError<T> || isOption<D>) c.take(std::forward<T>(v));
        else otherwise.emplace(std::forward<T>(v));
    }

    static void launch(Call c);
    static void run(const Call& c);
};

/** Ce que rend une lecture qui a échoué. */
inline const std::string DAE = "DATA_ACCESS_ERROR";

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::DAE;
    using ::ai::tambo::tmodeler::TGate;
}
