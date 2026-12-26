/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/Log.h"

#include <iostream>
#include <mutex>

namespace ai::tambo::tmodeler {

namespace {

struct Writer {
    std::mutex lock;
    std::function<void(const std::string&)> to;
};

Writer& writer() {
    static Writer* w = new Writer();        // jamais détruit : on peut encore écrire pendant la fermeture du programme
    return *w;
}

void write(const std::string& line) {
    Writer& w = writer();
    std::function<void(const std::string&)> to;
    {
        std::lock_guard<std::mutex> g(w.lock);
        to = w.to;
        if (!to) {
            std::cout << line << std::endl;
            return;
        }
    }
    to(line);
}

} // namespace

int Log::level = 1;

void Log::to(std::function<void(const std::string&)> v) {
    std::lock_guard<std::mutex> g(writer().lock);
    writer().to = std::move(v);
}

void Log::r(const std::string& s) {
#ifdef RELEASE
    write("___RELEASE__> " + s);
#else
    (void) s;
#endif
}

void Log::d(const std::string& s) { write("> " + s); }

void Log::i(int v, const std::string& s) {
    if (v >= level) write("i> " + s);
}

void Log::tm(const std::string& s) { write("TModeler : " + s); }

} // namespace ai::tambo::tmodeler
