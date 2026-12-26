/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <algorithm>
#include <atomic>
#include <memory>
#include "extension/synchronization/TSyncEngine.h"
#include "feature/FeatureLock.h"
#include "feature/Optimization.h"
#include "feature/Stage.h"
#include "feature/SubProgressTracker.h"
#include "feature/TBand.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

// ---------------------------------------------------------------- ses étapes

std::pair<int, int> range(Stage stage) {
    switch (stage) {
        case Stage::FS_RECEIVED: return { 0, 5 };
        case Stage::FS_STARTED: return { 5, 10 };
        case Stage::TSM_SCHEDULED: return { 10, 15 };
        case Stage::TSM_STARTED: return { 15, 20 };
        case Stage::META_PREPARING: return { 20, 30 };
        case Stage::META_LOADING: return { 30, 40 };
        case Stage::REQUESTING: return { 40, 55 };
        case Stage::RESPONSE_READY: return { 55, 65 };
        case Stage::STREAMING: return { 65, 80 };
        case Stage::PARSING: return { 80, 99 };
        case Stage::COMPLETED: case Stage::FAILED: break;
    }
    return { 100, 100 };
}

int computeProgress(Stage stage, std::optional<int> subProgress) {
    const auto [first, last] = range(stage);
    return first + (subProgress ? (last - first) * *subProgress / 100 : 0);
}

int SubProgressTracker::update(std::size_t inputSize) {
    _processed += inputSize;
    const std::size_t part = _processed * 100 / std::max<std::size_t>(1, total);
    _last = std::max(_last, static_cast<int>(std::min<std::size_t>(100, part)));
    return _last;
}

// ---------------------------------------------------------------- ses réglages

std::string wire(ResponseMode mode) {
    switch (mode) {
        case ResponseMode::TEXT: return "text";
        case ResponseMode::AUTO: return "auto";
        case ResponseMode::FILE: break;
    }
    return "file";
}

const OptimizationLevel& levelOf(Optimization v) {
    static const auto* all = new std::vector<OptimizationLevel>{
        {},
        { true, true, std::nullopt, std::nullopt, false },
        { true, true, ResponseMode::TEXT, 1, false },
        { true, true, ResponseMode::TEXT, 0, true },
    };
    return (*all)[static_cast<std::size_t>(v)];
}

// ---------------------------------------------------------------- sa place

void FeatureLock::controlled(const TApp* app, std::function<void(const Done&)> block) {
    if (TModeler::getInstance().syncEngine().concurrencyReadWrite) return block([] {});
    struct Place {
        explicit Place(const TApp* app) : app(app) {}
        ~Place() { give(); }
        void give() { if (held.exchange(false)) TBand::release(app); }
        const TApp* const app;
        std::atomic<bool> held{ true };
    };
    TBand::acquire(app, [app, block = std::move(block)] {
        const auto place = std::make_shared<Place>(app);
        block([place] { place->give(); });
    });
}

} // namespace ai::tambo::tmodeler
