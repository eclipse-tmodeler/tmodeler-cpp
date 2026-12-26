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

#include <mutex>

namespace ai::tambo::tmodeler {

/** Un verrou que le même fil peut reprendre : `lock.locked([&] { … })`. */
class TLock {
public:
    void lock() { _lock.lock(); }
    void unlock() { _lock.unlock(); }
    bool tryLock() { return _lock.try_lock(); }
    template <class F>
    auto locked(F&& block) { std::lock_guard<std::recursive_mutex> g(_lock); return block(); }

private:
    std::recursive_mutex _lock;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::utils {
    using ::ai::tambo::tmodeler::TLock;
}
