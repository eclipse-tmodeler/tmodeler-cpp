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

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ai::tambo::tmodeler {

/** Ce que rend `StateFlow::collect` : tant que [stop] n'est pas appelé, il est prévenu de chaque changement. */
class Tcollector {
public:
    explicit Tcollector(std::function<void()> read) : _read(std::move(read)) {}
    void stop() { _stopped = true; }
    bool isStopped() const { return _stopped; }

    /** Une nouvelle valeur l'attend. S'il est déjà en train d'en lire une, il la lira juste après. */
    void tell();

private:
    std::function<void()> _read;
    std::mutex _mutex;
    bool _running = false, _again = false;
    std::atomic<bool> _stopped{ false };
};

/** Ce qu'un flux garde, quel que soit le type de sa valeur. */
class TflowState {
public:
    mutable std::mutex mutex;
    std::uint64_t version = 1;

    void add(const std::shared_ptr<Tcollector>& one);
    /** Prévient les abonnés ; à appeler sans le verrou. */
    void tell();

private:
    std::vector<std::shared_ptr<Tcollector>> _collectors;
};

/**
 * Une valeur qu'on lit quand on veut, et dont on est prévenu quand elle change ; le même qu'en Kotlin.
 *
 *     if (flow.isLoading.value()) …
 *     flow.rows.collect([](const std::vector<TFlowX::Row>& rows) { TGate::main([rows] { … }); });
 *
 * Copié, c'est le même flux.
 */
template <class T>
class StateFlow {
public:
    /** Sa valeur en ce moment. */
    T value() const { return *now(); }
    operator T() const { return value(); }
    /** La même, sans la copier ; ce qui arrive ensuite au flux ne la change plus. */
    std::shared_ptr<const T> now() const {
        const std::lock_guard<std::mutex> lock(_state->mutex);
        return _state->value;
    }
    /**
     * Donne la valeur à [seen] tout de suite, puis à chaque changement, sur le fil qui l'a faite. Des changements arrivés pendant
     * qu'il en lit une ne font qu'un appel de plus, avec la dernière.
     */
    std::shared_ptr<Tcollector> collect(std::function<void(const T&)> seen) const {
        const std::weak_ptr<State> from = _state;
        const auto one = std::make_shared<Tcollector>([from, seen = std::move(seen), last = std::uint64_t(0)]() mutable {
            std::shared_ptr<const T> v;
            if (const std::shared_ptr<State> s = from.lock()) {
                const std::lock_guard<std::mutex> lock(s->mutex);
                if (s->version == last) return;
                last = s->version;
                v = s->value;
            }
            if (v) seen(*v);
        });
        _state->add(one);
        one->tell();
        return one;
    }

protected:
    struct State : TflowState {
        explicit State(T v) : value(std::make_shared<T>(std::move(v))) {}
        std::shared_ptr<T> value;
    };
    explicit StateFlow(T v) : _state(std::make_shared<State>(std::move(v))) {}

    std::shared_ptr<State> _state;
};

/** Un [StateFlow] dont on change la valeur. */
template <class T>
class MutableStateFlow : public StateFlow<T> {
    static constexpr bool COMPARED = std::is_scalar_v<T> || std::is_same_v<T, std::string>;

public:
    explicit MutableStateFlow(T v = T()) : StateFlow<T>(std::move(v)) {}

    using StateFlow<T>::value;
    /** La même valeur que celle qui y est ne prévient personne. */
    void value(T v) {
        {
            const std::lock_guard<std::mutex> lock(this->_state->mutex);
            if constexpr (COMPARED) if (*this->_state->value == v) return;
            this->_state->value = std::make_shared<T>(std::move(v));
            this->_state->version++;
        }
        this->_state->tell();
    }
    /** Change la valeur sans qu'un autre fil s'y glisse : `update([](auto& all) { all.push_back(x); })`. */
    template <class F>
    void update(F&& change) {
        {
            const std::lock_guard<std::mutex> lock(this->_state->mutex);
            std::shared_ptr<T>& now = this->_state->value;
            if (now.use_count() > 1) now = std::make_shared<T>(*now);                   // quelqu'un lit celle-là
            else std::atomic_thread_fence(std::memory_order_acquire);
            change(*now);
            this->_state->version++;
        }
        this->_state->tell();
    }
    /** Met [v] si la valeur est encore [expected] ; faux sinon. */
    bool compareAndSet(const T& expected, T v) {
        {
            const std::lock_guard<std::mutex> lock(this->_state->mutex);
            if (!(*this->_state->value == expected)) return false;
            if (expected == v) return true;
            this->_state->value = std::make_shared<T>(std::move(v));
            this->_state->version++;
        }
        this->_state->tell();
        return true;
    }
};

} // namespace ai::tambo::tmodeler
