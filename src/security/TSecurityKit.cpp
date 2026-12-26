/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include "security/TSecurityKit.h"
#include <algorithm>
#include <stdexcept>
#include "extension/security/TSecurityEngine.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

namespace {

TSecurityEngine& engine() { return TModeler::getInstance().securityEngine(); }

/** Compare tout, même après la première différence : la durée ne dit pas où elle est. */
template <class S>
bool same(const S& a, const S& b) {
    if (a.size() != b.size()) return false;
    unsigned different = 0;
    for (std::size_t i = 0; i < a.size(); i++) different |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return different == 0;
}

} // namespace

bool THash::available() { return engine().hashDeep->available(); }
std::string THash::of(const Bytes& bytes) { return TSecurityEngine::hex(engine().hashDeep->sha256(bytes)); }
std::string THash::sha512(const std::string& text) { return TSecurityEngine::hex(engine().hashDeep->sha512(TSecurityEngine::bytes(text))); }

bool THmac::available() { return engine().hmacDeep->available(); }
std::string THmac::key() { return TSecurityEngine::b64(engine().randomDeep->bytes(32)); }
std::string THmac::of(const std::string& text, const std::string& key) {
    return TSecurityEngine::hex(engine().hmacDeep->sha256(TSecurityEngine::unb64(key), TSecurityEngine::bytes(text)));
}
bool THmac::verify(const std::string& text, const std::string& key, const std::string& mac) { return same(of(text, key), mac); }

int TPassword::iterations = 100'000;
bool TPassword::available() { return engine().passwordDeep->available(); }

std::string TPassword::hash(const std::string& password) {
    const Bytes salt = engine().randomDeep->bytes(16);
    const Bytes h = engine().passwordDeep->derive(TSecurityEngine::bytes(password), salt, iterations, 32);
    return "pbkdf2-sha256$" + std::to_string(iterations) + "$" + TSecurityEngine::b64(salt) + "$" + TSecurityEngine::b64(h);
}

bool TPassword::verify(const std::string& password, const std::string& stored) {
    std::vector<std::string> parts(1);
    for (const char c : stored) {
        if (c == '$') parts.emplace_back();
        else parts.back() += c;
    }
    if (parts.size() != 4 || parts[0] != "pbkdf2-sha256") return false;
    try {
        std::size_t read = 0;
        const int turns = std::stoi(parts[1], &read);
        if (read != parts[1].size()) return false;
        const Bytes expected = TSecurityEngine::unb64(parts[3]);
        return same(engine().passwordDeep->derive(TSecurityEngine::bytes(password), TSecurityEngine::unb64(parts[2]), turns, static_cast<int>(expected.size())), expected);
    }
    catch (const std::logic_error&) { return false; }       // un nombre ou du Base64 illisible
}

std::string TPassword::key(const std::string& password, const std::string& salt) {
    return TSecurityEngine::b64(engine().passwordDeep->derive(TSecurityEngine::bytes(password), TSecurityEngine::unb64(salt), iterations, 32));
}

bool TKeyExchange::available() { return engine().keyExchangeDeep->available(); }
TKeyPair TKeyExchange::keys() { return engine().keyExchangeDeep->generateKeys(); }
std::string TKeyExchange::shared(const std::string& myPrivate, const std::string& theirPublic) {
    return TSecurityEngine::b64(engine().hashDeep->sha256(engine().keyExchangeDeep->shared(TSecurityEngine::unb64(myPrivate), TSecurityEngine::unb64(theirPublic))));
}

bool TSign::available() { return engine().signDeep->available(); }
TKeyPair TSign::keys() { return engine().signDeep->generateKeys(); }
std::string TSign::sign(const std::string& text, const std::string& privateKey) {
    return TSecurityEngine::b64(engine().signDeep->sign(TSecurityEngine::unb64(privateKey), TSecurityEngine::bytes(text)));
}
bool TSign::verify(const std::string& text, const std::string& signature, const std::string& publicKey) {
    try { return engine().signDeep->verify(TSecurityEngine::unb64(publicKey), TSecurityEngine::bytes(text), TSecurityEngine::unb64(signature)); }
    catch (const std::invalid_argument&) { return false; }
}

bool TBlindIndex::available() { return engine().hmacDeep->available(); }
std::string TBlindIndex::of(const std::string& value) { return engine().blindIndex(value); }
std::string TBlindIndex::of(const std::string& value, const std::string& key) { return engine().blindIndex(value, TSecurityEngine::unb64(key)); }

bool TKeyStore::available() { return engine().cipherDeep->available() && engine().passwordDeep->available(); }
std::string TKeyStore::exportKeys(const std::string& password) { return engine().exportKeys(password); }
bool TKeyStore::importKeys(const std::string& blob, const std::string& password) { return engine().importKeys(blob, password); }

} // namespace ai::tambo::tmodeler
