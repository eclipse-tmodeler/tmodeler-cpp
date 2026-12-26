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
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

#include "JsonReader.h"
#include "Log.h"
#include "TobGb.h"
#include "Ttime.h"
#include "Treflector.h"

namespace ai::tambo::tmodeler {

/** La base des classes écrites par l'application, avec les outils pour des listes d'objets. */
class Tob : public TobGb {
public:
    using TobGb::data;
    using TobGb::parse;
    using TobGb::clazz;

    /** La classe [T], sans avoir d'objet. */
    template <typename T>
    static Tclass& clazz() { return Treflector::of<T>(); }

    template <typename T>
    static std::string data(const std::vector<T>& objects, const std::vector<std::string>* includes = nullptr, const std::vector<std::string>* excludes = nullptr);
    template <typename T>
    static std::string data(const std::vector<T*>& objects);

    template <typename T>
    static std::vector<T> parse(const std::string& json, bool isDeepLinkResolve = true);
    template <typename T>
    static std::vector<T*> parse_ptr(const std::string& json);
    template <typename... Ts>
    static std::vector<std::tuple<Ts...>> parseTuples(const std::string& json, bool isDeepLinkResolve = true);

    /** Objet par objet, sans tout charger en mémoire : `Tob::parseSequence<Road>(json, [](Road& r) { … })`. */
    template <typename T, typename F>
    static void parseSequence(const std::string& json, F each);
    template <typename T>
    static std::vector<T> parseList(const std::string& json);
    /** La même chose pour la liste rangée sous une clé. */
    template <typename T, typename F>
    static void parseSequenceForKey(const std::string& json, const std::string& key, F each);

    template <typename T>
    static T* ptr() { static T* o = new T(); return o; }
    template <typename T>
    static T& instance() { static T o; return o; }
    template <typename T>
    static T init() { return T(); }

private:
    /** Donne chaque objet d'une liste JSON à [each] ; rien si le texte est illisible. */
    static void read(const std::string& json, const std::function<void(const Json&)>& each);
    static void readRows(const std::string& json, std::size_t width, const std::function<void(const std::vector<const Json*>&)>& each);
};

template <typename T>
std::string Tob::data(const std::vector<T>& objects, const std::vector<std::string>* includes, const std::vector<std::string>* excludes) {
    static_assert(std::is_base_of_v<TobGb, T>, "TModeler : cet objet doit heriter de Tob ou de TModel");
    std::string r = "[";
    for (const T& o : objects) r += (r.size() == 1 ? "" : ",") + o.data(includes, excludes);
    return r + "]";
}

template <typename T>
std::string Tob::data(const std::vector<T*>& objects) {
    std::string r = "[";
    for (const T* o : objects) if (o) r += (r.size() == 1 ? "" : ",") + o->data();
    return r + "]";
}

template <typename T>
std::vector<T> Tob::parse(const std::string& json, bool isDeepLinkResolve) {
    static_assert(std::is_base_of_v<TobGb, T>, "TModeler : cet objet doit heriter de Tob ou de TModel");
    std::vector<T> r;
    read(json, [&](const Json& o) {
        r.emplace_back();
        r.back().deepLinkResolve(isDeepLinkResolve);
        r.back().parse(o);
    });
    return r;
}

template <typename T>
std::vector<T*> Tob::parse_ptr(const std::string& json) {
    std::vector<T*> r;
    read(json, [&](const Json& o) {
        r.push_back(new T());
        r.back()->parse(o);
    });
    return r;
}

template <typename... Ts>
std::vector<std::tuple<Ts...>> Tob::parseTuples(const std::string& json, bool isDeepLinkResolve) {
    std::vector<std::tuple<Ts...>> r;
    readRows(json, sizeof...(Ts), [&](const std::vector<const Json*>& row) {
        r.emplace_back();
        std::apply([&](auto&... o) {
            std::size_t i = 0;
            ((o.deepLinkResolve(isDeepLinkResolve), o.parse(*row[i++])), ...);
        }, r.back());
    });
    return r;
}

template <typename T, typename F>
void Tob::parseSequence(const std::string& json, F each) {
    for (JsonReader reader(json); reader.hasNext();) {
        T o;
        o.parse(reader.nextObject());
        each(o);
    }
}

template <typename T>
std::vector<T> Tob::parseList(const std::string& json) {
    std::vector<T> r;
    parseSequence<T>(json, [&](T& o) { r.push_back(std::move(o)); });
    return r;
}

template <typename T, typename F>
void Tob::parseSequenceForKey(const std::string& json, const std::string& key, F each) {
    for (JsonKeyArrayReader reader(json, key); reader.hasNext();) {
        T o;
        o.deepLinkResolve(false);
        o.parse(reader.nextObject());
        each(o);
    }
}

/** Le texte d'un nombre ou d'un texte. */
template <typename T>
std::string str(const T& v) {
    if constexpr (std::is_arithmetic_v<T>) return std::to_string(v);
    else return std::string(v);
}

template <typename T, typename... Args>
std::vector<T> list(Args&&... args) { return { std::forward<Args>(args)... }; }
template <typename T, typename... Args>
std::vector<T*> list(Args*... args) { return { args... }; }

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::core {
    using ::ai::tambo::tmodeler::Tob;
}
