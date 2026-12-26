/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "extension/security/TSecurityEngine.h"

#include <stdexcept>
#include "core/Log.h"
#include "model/TBaseModel.h"

namespace ai::tambo::tmodeler {

const std::string TSecurityEngine::PREFIX = "tv1:";
const std::string TSecurityEngine::STORE_PREFIX = "tk1:";

namespace {

const std::string RSA = "rsa";
const std::string BOX = "box";

std::string family(const TSecure& scheme) { return dynamic_cast<const TBox*>(&scheme) ? BOX : RSA; }
std::string slot(const std::string& family, const std::string& id) { return family + "|" + id; }

std::string replaced(std::string s, const std::string& what, const std::string& by) {
    for (std::size_t at = 0; (at = s.find(what, at)) != std::string::npos; at += by.size()) s.replace(at, what.size(), by);
    return s;
}
std::string escape(const std::string& id) { return replaced(replaced(id, "%", "%25"), ":", "%3A"); }
std::string unescape(const std::string& id) { return replaced(replaced(id, "%3A", ":"), "%25", "%"); }

std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> r(1);
    for (char c : s) if (c == by) r.emplace_back(); else r.back() += c;
    return r;
}

std::u16string utf16(const std::string& s) {
    std::u16string r;
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        char32_t v = more == 0 ? c : more == 1 ? c & 0x1F : more == 2 ? c & 0x0F : c & 0x07;
        bool good = more >= 0 && i + static_cast<std::size_t>(more < 0 ? 0 : more) < s.size();
        for (int k = 1; good && k <= more; k++) {
            const unsigned char n = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
            good = (n & 0xC0) == 0x80;
            v = (v << 6) | (n & 0x3F);
        }
        if (!good) { r += u'\uFFFD'; i++; continue; }
        i += static_cast<std::size_t>(more) + 1;
        if (v < 0x10000) r += static_cast<char16_t>(v);
        else {
            v -= 0x10000;
            r += static_cast<char16_t>(0xD800 + (v >> 10));
            r += static_cast<char16_t>(0xDC00 + (v & 0x3FF));
        }
    }
    return r;
}

std::string utf8(const std::u16string& s) {
    std::string r;
    for (std::size_t i = 0; i < s.size(); i++) {
        char32_t v = s[i];
        if (v >= 0xD800 && v < 0xDC00 && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] < 0xE000) v = 0x10000 + ((v - 0xD800) << 10) + (s[++i] - 0xDC00);
        else if (v >= 0xD800 && v < 0xE000) v = 0xFFFD;
        if (v < 0x80) r += static_cast<char>(v);
        else if (v < 0x800) { r += static_cast<char>(0xC0 | (v >> 6)); r += static_cast<char>(0x80 | (v & 0x3F)); }
        else if (v < 0x10000) { r += static_cast<char>(0xE0 | (v >> 12)); r += static_cast<char>(0x80 | ((v >> 6) & 0x3F)); r += static_cast<char>(0x80 | (v & 0x3F)); }
        else { r += static_cast<char>(0xF0 | (v >> 18)); r += static_cast<char>(0x80 | ((v >> 12) & 0x3F)); r += static_cast<char>(0x80 | ((v >> 6) & 0x3F)); r += static_cast<char>(0x80 | (v & 0x3F)); }
    }
    return r;
}

} // namespace

void TSecurityError::absent() {
    throw TSecurityError("TModeler : la sécurité n'est pas disponible dans cette version. Elle se branche au démarrage : TModeler::start().security(...).");
}

void TSecurityEngine::protect(TBaseModel& model) { Log::d("🔐 Protecting " + model.getModelName()); }

void TSecurityEngine::authorize(TBaseModel& model) { Log::d("✅ Checking access for " + model.getModelName()); }

// ------------------------------------------------------------ les clés

TSecurityEngine& TSecurityEngine::key(const std::string& v) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    _key = v;
    _derived.clear();
    return *this;
}

std::string TSecurityEngine::sharedKey() const {
    if (!_key) throw TSecurityError("TModeler : la clé de l'application n'est pas posée. Donne-la au moteur de sécurité au démarrage.");
    return *_key;
}

std::string TSecurityEngine::me() const {
    std::lock_guard<std::recursive_mutex> g(_lock);
    return _me;
}

TNodeKey TSecurityEngine::me(const TNodeRef& node) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    TNodeKey k = keys(node);
    _me = k.id;
    return k;
}

TNodeKey TSecurityEngine::keys(const TNodeRef& node, const TSecure& scheme) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    return localKeys(node.id, family(scheme));
}

std::string TSecurityEngine::publicKey(const TNodeRef& node, const TSecure& scheme) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    for (const auto& [at, k] : _keyring) if (at == slot(family(scheme), node.id)) return k.publicKey;
    return keys(node, scheme).publicKey;
}

TSecurityEngine& TSecurityEngine::know(const TNodeRef& node, const std::string& publicKey) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    const std::string at = slot(boxDeep->isPublicKey(publicKey) ? BOX : RSA, node.id);
    for (auto& [s, k] : _keyring) if (s == at) {
        if (!k.privateKey) k = { node.id, publicKey, std::nullopt };
        return *this;
    }
    _keyring.push_back({ at, { node.id, publicKey, std::nullopt } });
    return *this;
}

std::optional<TNodeKey> TSecurityEngine::local(const std::string& fam, const std::string& id) const {
    for (const auto& [s, k] : _keyring) if (s == slot(fam, id) && k.privateKey) return k;
    return std::nullopt;
}

TNodeKey TSecurityEngine::localKeys(const std::string& id, const std::string& fam) {
    if (auto k = local(fam, id)) return *k;
    const TKeyPair pair = fam == BOX ? boxDeep->generateKeys() : asymmetricDeep->generateKeys();
    const TNodeKey made{ id, pair.publicKey, pair.privateKey };
    for (auto& [s, k] : _keyring) if (s == slot(fam, id)) return k = made;
    _keyring.push_back({ slot(fam, id), made });
    return made;
}

TNodeKey TSecurityEngine::known(const std::string& fam, const std::string& id) const {
    for (const auto& [s, k] : _keyring) if (s == slot(fam, id)) return k;
    throw TSecurityError("TModeler : la clé publique du nœud « " + id + " » est inconnue : TSecurity::know(node, publicKey).");
}

// ------------------------------------------------------------ chiffrer, déchiffrer

std::string TSecurityEngine::code(char kind, const std::string& clear, const TNodeKey& from, const TNodeKey* to, int level) {
    if (kind == 'b') return b64(boxDeep->seal(bytes(clear), from, to));
    if (kind == 'h') return pack(hybridDeep->encrypt(utf16(clear), from, to, level));
    return pack(asymmetricDeep->encrypt(utf16(clear), to ? to->publicKey : *from.privateKey));
}

std::string TSecurityEngine::graph(char kind, const std::string& fam, const std::string& clear, const std::string& to, int level) {
    if (_me.empty()) throw TSecurityError("TModeler : aucun nœud connecté : TSecurity::me(node).");
    const TNodeKey from = localKeys(_me, fam);
    std::optional<TNodeKey> dest;
    if (!to.empty()) dest = known(fam, to);
    std::string r = PREFIX + kind + ":" + escape(from.id) + ":" + (dest ? escape(dest->id) : "") + ":" + code(kind, clear, from, dest ? &*dest : nullptr, level);
    if (dest && dest->id != from.id) r += ":" + code(kind, clear, from, &from, level);          // copie pour l'émetteur : il relit ce qu'il a envoyé
    return r;
}

std::string TSecurityEngine::seal(const std::string& clear, const TSecure& scheme, const std::string& to) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    if (dynamic_cast<const TSymmetric*>(&scheme)) return PREFIX + "s:" + pack(symmetricDeep->encrypt(utf16(clear), sharedKey()));
    if (dynamic_cast<const TCipher*>(&scheme)) return PREFIX + "c:" + b64(cipherDeep->encrypt(derivedKey("tcipher"), bytes(clear)));
    if (dynamic_cast<const TBox*>(&scheme)) return graph('b', BOX, clear, to, 0);
    if (auto h = dynamic_cast<const THybrid*>(&scheme)) return graph('h', RSA, clear, to, h->level);
    return graph('a', RSA, clear, to, 0);
}

std::optional<std::string> TSecurityEngine::open(const std::string& value, const std::string& reader) {
    if (!isSealed(value)) return value;
    std::lock_guard<std::recursive_mutex> g(_lock);
    const std::vector<std::string> parts = split(value.substr(PREFIX.size()), ':');
    try {
        if (parts[0] == "s") return utf8(symmetricDeep->decrypt(unpack(parts.at(1)), sharedKey()));
        if (parts[0] == "c") {
            const std::optional<Bytes> clear = cipherDeep->decrypt(derivedKey("tcipher"), unb64(parts.at(1)));
            return clear ? std::optional<std::string>(text(*clear)) : std::nullopt;
        }
        if (parts[0] == "a" || parts[0] == "h" || parts[0] == "b") return openGraph(parts, reader);
    }
    catch (const TSecurityError&) { throw; }
    catch (const std::exception&) {}                    // une valeur modifiée ne se lit pas
    return std::nullopt;
}

std::optional<std::string> TSecurityEngine::openGraph(const std::vector<std::string>& parts, const std::string& reader) {
    const std::string fam = parts[0] == "b" ? BOX : RSA;
    const std::string from = unescape(parts.at(1)), to = unescape(parts.at(2)), who = reader.empty() ? _me : reader;
    const TNodeKey fromKey = known(fam, from);
    std::string payload = parts.at(3);
    std::optional<TNodeKey> key;
    if (!to.empty()) {
        if (who == to) key = local(fam, to);
        else if (who == from && parts.size() > 4) { payload = parts[4]; key = local(fam, from); }
        if (!key) return std::nullopt;
    }
    if (parts[0] == "b") {
        const std::optional<Bytes> clear = boxDeep->open(unb64(payload), fromKey, key ? &*key : nullptr);
        return clear ? std::optional<std::string>(text(*clear)) : std::nullopt;
    }
    if (parts[0] == "h") {
        const std::optional<std::u16string> clear = hybridDeep->decrypt(unpack(payload), fromKey, key ? &*key : nullptr);
        return clear ? std::optional<std::string>(utf8(*clear)) : std::nullopt;
    }
    return utf8(asymmetricDeep->decrypt(unpack(payload), key ? *key->privateKey : fromKey.publicKey));
}

// ------------------------------------------------------------ clés dérivées, trousseau

Bytes TSecurityEngine::derivedKey(const std::string& purpose) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    const auto it = _derived.find(purpose);
    if (it != _derived.end()) return it->second;
    return _derived[purpose] = passwordDeep->derive(bytes(sharedKey()), bytes("tvault:" + purpose), DERIVE_ITERATIONS, 32);
}

std::string TSecurityEngine::blindIndex(const std::string& value) { return blindIndex(value, derivedKey("index")); }
std::string TSecurityEngine::blindIndex(const std::string& value, const Bytes& key) { return hex(hmacDeep->sha256(key, bytes(value))); }

std::string TSecurityEngine::exportKeys(const std::string& password) {
    std::lock_guard<std::recursive_mutex> g(_lock);
    std::string all;
    for (const auto& [s, k] : _keyring) {
        if (!k.privateKey) continue;
        all += (all.empty() ? "" : "\n") + s.substr(0, s.find('|')) + "\t" + k.id + "\t" + k.publicKey + "\t" + *k.privateKey;
    }
    Bytes r = randomDeep->bytes(16);
    const Bytes k = passwordDeep->derive(bytes(password), r, STORE_ITERATIONS, 32);
    const Bytes sealed = cipherDeep->encrypt(k, bytes(all), bytes(STORE_PREFIX));
    r.insert(r.end(), sealed.begin(), sealed.end());
    return STORE_PREFIX + b64(r);
}

bool TSecurityEngine::importKeys(const std::string& blob, const std::string& password) {
    if (blob.compare(0, STORE_PREFIX.size(), STORE_PREFIX) != 0) return false;
    Bytes all;
    try { all = unb64(blob.substr(STORE_PREFIX.size())); }
    catch (const std::invalid_argument&) { return false; }
    if (all.size() < 16) return false;
    std::lock_guard<std::recursive_mutex> g(_lock);
    const Bytes k = passwordDeep->derive(bytes(password), Bytes(all.begin(), all.begin() + 16), STORE_ITERATIONS, 32);
    const std::optional<Bytes> clear = cipherDeep->decrypt(k, Bytes(all.begin() + 16, all.end()), bytes(STORE_PREFIX));
    if (!clear) return false;
    if (!clear->empty()) for (const std::string& line : split(text(*clear), '\n')) {
        const std::vector<std::string> v = split(line, '\t');
        if (v.size() != 4) return false;
        const TNodeKey key{ v[1], v[2], v[3] };
        bool found = false;
        for (auto& [s, old] : _keyring) if (s == slot(v[0], v[1])) { old = key; found = true; }
        if (!found) _keyring.push_back({ slot(v[0], v[1]), key });
    }
    return true;
}

// ------------------------------------------------------------ octets et textes

std::string TSecurityEngine::b64(const Bytes& in) {
    static const char* const abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string r;
    r.reserve((in.size() + 2) / 3 * 4);
    for (std::size_t i = 0; i < in.size(); i += 3) {
        const std::uint32_t v = (static_cast<std::uint32_t>(in[i]) << 16) | (i + 1 < in.size() ? static_cast<std::uint32_t>(in[i + 1]) << 8 : 0u) | (i + 2 < in.size() ? in[i + 2] : 0u);
        r += abc[v >> 18];
        r += abc[(v >> 12) & 63];
        r += i + 1 < in.size() ? abc[(v >> 6) & 63] : '=';
        r += i + 2 < in.size() ? abc[v & 63] : '=';
    }
    return r;
}

Bytes TSecurityEngine::unb64(const std::string& s) {
    auto digit = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        return c == '+' ? 62 : c == '/' ? 63 : -1;
    };
    if (s.size() % 4) throw std::invalid_argument("Base64");
    Bytes r;
    r.reserve(s.size() / 4 * 3);
    for (std::size_t i = 0; i < s.size(); i += 4) {
        const bool last = i + 4 == s.size();
        const int pad = last && s[i + 3] == '=' ? (s[i + 2] == '=' ? 2 : 1) : 0;
        std::uint32_t v = 0;
        for (std::size_t k = 0; k < 4; k++) {
            const int d = k + static_cast<std::size_t>(pad) >= 4 ? 0 : digit(s[i + k]);
            if (d < 0) throw std::invalid_argument("Base64");
            v = (v << 6) | static_cast<std::uint32_t>(d);
        }
        r.push_back(static_cast<std::uint8_t>(v >> 16));
        if (pad < 2) r.push_back(static_cast<std::uint8_t>(v >> 8));
        if (pad < 1) r.push_back(static_cast<std::uint8_t>(v));
    }
    return r;
}

std::string TSecurityEngine::hex(const Bytes& in) {
    static const char* const abc = "0123456789abcdef";
    std::string r;
    for (std::uint8_t b : in) { r += abc[b >> 4]; r += abc[b & 15]; }
    return r;
}

std::string TSecurityEngine::pack(const std::u16string& s) {
    Bytes r;
    for (char16_t c : s) { r.push_back(static_cast<std::uint8_t>(c >> 8)); r.push_back(static_cast<std::uint8_t>(c)); }
    return b64(r);
}

std::u16string TSecurityEngine::unpack(const std::string& s) {
    const Bytes b = unb64(s);
    std::u16string r;
    for (std::size_t i = 0; i + 1 < b.size(); i += 2) r += static_cast<char16_t>((b[i] << 8) | b[i + 1]);
    return r;
}

} // namespace ai::tambo::tmodeler
