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

namespace ai::tambo::tmodeler {

/**
 * Le fil de l'écran. L'application dit comment y aller ([with]) ; l'adaptateur Qt le fait tout seul.
 * Sans elle, le travail est fait tout de suite, sur le fil qui l'a demandé.
 */
class MainDispatcher {
public:
    using Post = std::function<void(std::function<void()> task)>;

    /** [post] fait le travail sur le fil de l'écran ; tout de suite si on y est déjà. */
    static void with(Post post);
    static void immediate(std::function<void()> task);
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::scheduler {
    using ::ai::tambo::tmodeler::MainDispatcher;
}
