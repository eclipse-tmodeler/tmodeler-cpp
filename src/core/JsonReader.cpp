/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "core/JsonReader.h"

#include <stdexcept>

namespace ai::tambo::tmodeler {

namespace {

std::size_t afterBracket(const std::string& json, std::size_t from) {
    const std::size_t at = json.find('[', from);
    return at == std::string::npos ? json.size() : at + 1;
}

std::size_t afterKey(const std::string& json, const std::string& key) {
    const std::string pattern = "\"" + key + "\"";
    const std::size_t at = json.find(pattern);
    if (at == std::string::npos) throw std::runtime_error("Key not found: " + key);
    return at + pattern.size();
}

} // namespace

JsonReader::JsonReader(const std::string& json) : JsonReader(json, 0) {}
JsonReader::JsonReader(const std::string& json, std::size_t from) : _json(json), _index(afterBracket(json, from)) {}
JsonKeyArrayReader::JsonKeyArrayReader(const std::string& json, const std::string& key) : JsonReader(json, afterKey(json, key)) {}

bool JsonReader::hasNext() {
    skipSpaces();
    return _index < _json.size() && _json[_index] != ']';
}

std::string JsonReader::nextObject() {
    skipSpaces();
    const std::size_t start = _index;
    int depth = 0;
    bool inString = false, escaped = false;
    while (_index < _json.size()) {
        const char c = _json[_index++];
        if (inString) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inString = false;
        }
        else if (c == '"') inString = true;
        else if (c == '{') depth++;
        else if (c == '}' && --depth == 0) break;
    }
    std::string r = _json.substr(start, _index - start);
    skipComma();
    return r;
}

void JsonReader::skipSpaces() {
    while (_index < _json.size() && (_json[_index] == ' ' || (_json[_index] >= '\t' && _json[_index] <= '\r'))) _index++;
}

void JsonReader::skipComma() {
    skipSpaces();
    if (_index < _json.size() && _json[_index] == ',') _index++;
}

} // namespace ai::tambo::tmodeler
