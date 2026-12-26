/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "scheduler/TGate.h"
#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include "core/Log.h"
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "modeler/TModeler.h"
#include "ms/TmsGb.h"
#include "scheduler/MainDispatcher.h"
#include "scheduler/TGateDispatcher.h"

namespace ai::tambo::tmodeler {

namespace {

/** Fait [block] ; l'erreur va à [onError], ou au journal quand personne ne l'attend. */
void guarded(const TGate::Block& block, const TGate::OnError& onError, bool alone) {
    if (!alone && !onError) return block();
    try { block(); }
    catch (const std::exception& e) {
        if (onError) onError(e);
        else Log::tm(std::string("TGate : ") + e.what());
    }
    catch (...) {
        const std::runtime_error e("erreur inconnue");
        if (onError) onError(e);
        else Log::tm(std::string("TGate : ") + e.what());
    }
}

// ---------------------------------------------------------------- les fils de travail

class Pool {
public:
    void post(std::function<void()> task) {
        std::lock_guard<std::mutex> g(_lock);
        _tasks.push_back(std::move(task));
        if (_idle >= _tasks.size() || _threads >= MAX) return _wake.notify_one();
        ++_threads;
        try { std::thread([this] { work(); }).detach(); }
        catch (...) { if (--_threads == 0) throw; }                 // le PC n'en donne plus : ceux qui sont là feront tout
    }

private:
    static constexpr std::size_t MAX = 64;

    void work() {
        std::unique_lock<std::mutex> g(_lock);
        while (true) {
            ++_idle;
            const bool asked = _wake.wait_for(g, std::chrono::seconds(10), [&] { return !_tasks.empty(); });
            --_idle;
            if (!asked) break;
            std::function<void()> task = std::move(_tasks.front());
            _tasks.pop_front();
            g.unlock();
            guarded(task, nullptr, true);
            task = nullptr;                                         // ce qu'il gardait est rendu avant de reprendre le verrou
            g.lock();
        }
        --_threads;
    }

    std::mutex _lock;
    std::condition_variable _wake;
    std::deque<std::function<void()>> _tasks;
    std::size_t _threads = 0, _idle = 0;
};

// ---------------------------------------------------------------- le verrou d'une base

/** Écriture seule, lectures ensemble ; chacun passe dans l'ordre où il est arrivé. */
class BaseLock {
public:
    void lock(bool read) {
        std::unique_lock<std::mutex> g(_lock);
        const std::uint64_t mine = _next++;
        _wake.wait(g, [&] { return _turn == mine && !_writer && (read || _readers == 0); });
        if (read) ++_readers;
        else _writer = true;
        ++_turn;
        _wake.notify_all();
    }

    void unlock(bool read) {
        std::lock_guard<std::mutex> g(_lock);
        if (read) --_readers;
        else _writer = false;
        _wake.notify_all();
    }

private:
    std::mutex _lock;
    std::condition_variable _wake;
    std::uint64_t _next = 0, _turn = 0;
    int _readers = 0;
    bool _writer = false;
};

BaseLock& lockOf(const std::string& name) {
    static std::mutex* lock = new std::mutex();
    static auto* all = new std::map<std::string, std::unique_ptr<BaseLock>>();
    std::lock_guard<std::mutex> g(*lock);
    auto& mine = (*all)[name];
    if (!mine) mine = std::make_unique<BaseLock>();
    return *mine;
}

class Holding;

/** Le bloc que ce fil exécute. Un simple pointeur : avec MinGW, un objet gardé par fil est détruit après sa mémoire, à la fin du fil. */
thread_local const Holding* current = nullptr;

/** Tient ces bases, sauf celles que ce fil tient déjà. Toujours prises dans le même ordre : deux blocs ne peuvent pas s'attendre l'un l'autre. */
class Holding {
public:
    Holding(std::vector<std::string> names, bool read) : _outer(current), _read(read) {
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        for (std::string& n : names) {
            if (_outer && _outer->has(n)) continue;
            lockOf(n).lock(read);
            _mine.push_back(std::move(n));
        }
        current = this;
    }
    ~Holding() {
        current = _outer;
        for (auto n = _mine.rbegin(); n != _mine.rend(); ++n) lockOf(*n).unlock(_read);
    }
    Holding(const Holding&) = delete;
    Holding& operator=(const Holding&) = delete;

private:
    bool has(const std::string& name) const { return std::find(_mine.begin(), _mine.end(), name) != _mine.end() || (_outer && _outer->has(name)); }

    const Holding* _outer;
    std::vector<std::string> _mine;
    bool _read;
};

std::mutex& mainLock() {
    static std::mutex* one = new std::mutex();
    return *one;
}

MainDispatcher::Post& mainPost() {
    static auto* one = new MainDispatcher::Post();
    return *one;
}

} // namespace

void TGateDispatcher::io(std::function<void()> task) {
    static Pool* pool = new Pool();                                 // il vit autant que le programme
    pool->post(std::move(task));
}

void MainDispatcher::with(Post post) {
    std::lock_guard<std::mutex> g(mainLock());
    mainPost() = std::move(post);
}

void MainDispatcher::immediate(std::function<void()> task) {
    Post post;
    {
        std::lock_guard<std::mutex> g(mainLock());
        post = mainPost();
    }
    if (post) post(std::move(task));
    else task();
}

// ---------------------------------------------------------------- les données

void TGate::Call::add(std::string name) { bases.push_back([name = std::move(name)] { return name; }); }
void TGate::Call::add(const TmsGb& tms) { bases.push_back([tms] { return tms.db()->dbName; }); }
void TGate::Call::add(const Tdb& db) { add(db.dbName); }
void TGate::Call::add(const TApp& app) { for (std::string& n : app.dbNames()) add(std::move(n)); }

void TGate::launch(Call c) {
    TGateDispatcher::io([c = std::move(c)] { run(c); });
}

void TGate::run(const Call& c) {
    std::vector<std::string> names;
    for (const auto& base : c.bases) names.push_back(base());
    if (names.empty()) names.push_back(TModeler::getInstance().defaultDbName());
    const Holding here(std::move(names), c.rw == RW::READ);
    if (!c.block) return;
    if (!c.onError) return c.block();
    guarded([&] { TdbAtomic::strictly(true, c.block); }, c.onError, false);
}

// ---------------------------------------------------------------- le reste

void TGate::back(Block block, OnError onError) {
    TGateDispatcher::io([block = std::move(block), onError = std::move(onError)] { guarded(block, onError, true); });
}

void TGate::backAwait(const Block& block, const OnError& onError) { guarded(block, onError, false); }

void TGate::main(Block block, OnError onError) {
    MainDispatcher::immediate([block = std::move(block), onError = std::move(onError)] { guarded(block, onError, true); });
}

void TGate::mainAwait(const Block& block, const OnError& onError) {
    std::promise<void> done;
    MainDispatcher::immediate([&] {
        try {
            guarded(block, onError, false);
            done.set_value();
        }
        catch (...) { done.set_exception(std::current_exception()); }
    });
    done.get_future().get();
}

} // namespace ai::tambo::tmodeler
