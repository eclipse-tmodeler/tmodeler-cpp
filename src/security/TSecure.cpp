/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "security/TSecure.h"

#include "extension/security/TSecurityEngine.h"
#include "model/TBaseModel.h"
#include "modeler/TModeler.h"

namespace ai::tambo::tmodeler {

namespace {

TSecurityEngine& engine() { return TModeler::getInstance().securityEngine(); }

} // namespace

const std::string TV_PENDING("\0tv-to\0", 7);

std::string secure(const std::string& value, const TNodeRef& to) { return TV_PENDING + to.id + '\0' + value; }

TNodeRef::TNodeRef(const TBaseModel& model) : id(model.getModelName() + ":" + cellText(model.id.exists() ? model.id.getValue() : model._id.getValue())) {}

bool TCipher::available() { return engine().cipherDeep->available(); }
std::string TCipher::key() { return TSecurityEngine::b64(engine().randomDeep->bytes(32)); }
std::string TCipher::encrypt(const std::string& text) { return engine().seal(text, TCipher()); }
std::string TCipher::encrypt(const std::string& text, const std::string& key) {
    return TSecurityEngine::b64(engine().cipherDeep->encrypt(TSecurityEngine::unb64(key), TSecurityEngine::bytes(text)));
}
std::optional<std::string> TCipher::decrypt(const std::string& cipher) { return engine().open(cipher); }
std::optional<std::string> TCipher::decrypt(const std::string& cipher, const std::string& key) {
    try {
        const std::optional<Bytes> clear = engine().cipherDeep->decrypt(TSecurityEngine::unb64(key), TSecurityEngine::unb64(cipher));
        return clear ? std::optional<std::string>(TSecurityEngine::text(*clear)) : std::nullopt;
    }
    catch (const std::invalid_argument&) { return std::nullopt; }
}

bool TBox::available() { return engine().boxDeep->available(); }
std::string TBox::seal(const std::string& text) { return engine().seal(text, TBox()); }
std::string TBox::seal(const std::string& text, const TNodeRef& to) { return engine().seal(text, TBox(), to.id); }
std::optional<std::string> TBox::open(const std::string& box) { return engine().open(box); }
std::optional<std::string> TBox::open(const std::string& box, const TNodeRef& reader) { return engine().open(box, reader.id); }

TNodeKey TSecurity::me(const TNodeRef& node) { return engine().me(node); }
TNodeKey TSecurity::keys(const TNodeRef& node, const TSecure& scheme) { return engine().keys(node, scheme); }
std::string TSecurity::publicKey(const TNodeRef& node, const TSecure& scheme) { return engine().publicKey(node, scheme); }
void TSecurity::know(const TNodeRef& node, const std::string& publicKey) { engine().know(node, publicKey); }

} // namespace ai::tambo::tmodeler
