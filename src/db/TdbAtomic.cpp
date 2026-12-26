/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "db/TdbAtomic.h"

#include <algorithm>
#include <exception>

#include "core/Log.h"
#include "db/Tdb.h"
#include "field/utils/TLock.h"

namespace ai::tambo::tmodeler {

namespace {

constexpr std::size_t SHOWN = 5;

std::string summary(const std::vector<std::string>& reasons) {
    std::string r;
    for (std::size_t i = 0; i < reasons.size() && i < SHOWN; i++) r += (i ? " ; " : "") + reasons[i];
    if (reasons.size() > SHOWN) {
        const std::size_t more = reasons.size() - SHOWN;
        r += " ; et " + std::to_string(more) + " autre" + (more > 1 ? "s" : "");
    }
    return r;
}

/** Le groupe ouvert, protégé par son verrou ; jamais détruit : un fil peut encore écrire quand le programme s'arrête. */
struct State {
    TLock lock;
    std::vector<Tdb*> bases;
    std::vector<std::function<void()>> waiting, undoing;
    std::exception_ptr broken;
};

State& state() {
    static State* s = new State();
    return *s;
}

thread_local bool strict = false;
/** Les groupes ouverts l'un dans l'autre par ce fil ; tant qu'il y en a un, ce fil tient le verrou. */
thread_local int depth = 0;

/** Ce qui n'a pas été écrit est annulé : dans les bases, puis en mémoire. */
void close(State& s) {
    std::vector<Tdb*> undone;
    std::vector<std::function<void()>> back;
    undone.swap(s.bases);
    back.swap(s.undoing);
    s.waiting.clear();
    s.broken = nullptr;
    for (Tdb* db : undone) db->rollback();
    for (auto it = back.rbegin(); it != back.rend(); ++it) (*it)();
}

void save(State& s) {
    while (!s.bases.empty()) {
        if (!s.bases.front()->commit()) throw TdbRefused(s.bases.front()->dbName + " : enregistrement impossible");
        s.bases.erase(s.bases.begin());
    }
}

} // namespace

TdbRefused::TdbRefused(std::vector<std::string> reasons) : std::runtime_error(summary(reasons)), _reasons(std::move(reasons)) {}

TdbAtomic::Strict::Strict(bool on) : before(strict) { strict = on; }
TdbAtomic::Strict::~Strict() { strict = before; }
bool TdbAtomic::isStrict() { return strict; }

int TdbAtomic::refused(const TdbRefused& e, bool fromServer) {
    if (isOpen() || (strict && !fromServer)) throw e;
    Log::tm(e.what());
    return 0;
}

void TdbAtomic::group(const std::function<void()>& block) {
    State& s = state();
    std::vector<std::function<void()>> calls;
    {
        std::lock_guard<TLock> g(s.lock);
        depth++;
        try {
            block();
            if (depth == 1) {
                if (s.broken) std::rethrow_exception(s.broken);
                save(s);
                s.undoing.clear();
                calls = s.waiting;
            }
        }
        catch (...) {
            s.broken = std::current_exception();
            if (--depth == 0) close(s);
            throw;
        }
        if (--depth == 0) close(s);
    }
    if (!calls.empty()) strictly(false, [&] { for (const auto& c : calls) c(); });        // ce que fait un abonné ne concerne pas cet enregistrement
}

bool TdbAtomic::alone(Tdb& db, const std::function<void()>& block, bool wait) {
    State& s = state();
    if (wait) s.lock.lock();
    else if (!s.lock.tryLock()) return false;
    std::lock_guard<TLock> g(s.lock, std::adopt_lock);
    if (depth > 0 && std::find(s.bases.begin(), s.bases.end(), &db) == s.bases.end() && db.begin()) s.bases.push_back(&db);
    block();
    return true;
}

std::optional<bool> TdbAtomic::writeNow(Tdb& db, const std::function<bool()>& block) {
    std::optional<bool> r;
    alone(db, [&] { r = block(); }, false);
    return r;
}

void TdbAtomic::after(std::function<void()> action) {
    if (depth > 0) state().waiting.push_back(std::move(action));
    else strictly(false, action);
}

void TdbAtomic::undo(std::function<void()> action) {
    if (depth > 0) state().undoing.push_back(std::move(action));
}

bool TdbAtomic::isOpen() { return depth > 0; }

} // namespace ai::tambo::tmodeler
