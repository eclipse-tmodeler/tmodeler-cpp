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
#include "db/Tdb.h"
#include "db/TdbAtomic.h"
#include "model/TmEventBus.h"
#include "model/TModelGb.h"
#include "ms/TmsGb.h"
#include "ms/data/TdataCascade.h"
#include "ms/data/TdataChecker.h"
#include "ms/data/TdataLinks.h"
#include "ms/data/TdataRows.h"
#include "ms/data/TdataStates.h"

namespace ai::tambo::tmodeler {

namespace {

/** Seul un modèle synchronisable a un état, des liens notés, une suppression en deux temps. */
bool synced(const TmsGb& tms) { return tms.modelClass()->getAttr("_state") != nullptr; }

} // namespace

TdbRefused TmsGb::refused(const std::string& what) const {
    const std::string why = db()->lastError();
    return TdbRefused(modelClass()->name() + " : " + what + " par la base" + (why.empty() ? "" : " (" + why + ")"));
}

TmsGb::Later TmsGb::later(const Items& items, bool nested) {
    if (!nested) return [items](const std::function<void(TBaseModel&)>& f) { for (TBaseModel* o : items) f(*o); };
    std::vector<std::weak_ptr<TBaseModel*>> all;
    for (TBaseModel* o : items) all.push_back(o->alive());
    return [all](const std::function<void(TBaseModel&)>& f) { for (const auto& one : all) if (const auto o = one.lock()) f(**o); };
}

/** Si l'écriture ouverte est annulée, les objets neufs le redeviennent : sinon le prochain `save()` modifierait une ligne qui n'existe pas. */
void TmsGb::undoable(const Items& items, bool nested) {
    Items fresh, stateless;
    for (TBaseModel* o : items) if (!o->isCreated()) {
        fresh.push_back(o);
        if (o->clazz().getAttr("_state") && static_cast<TModelGb*>(o)->_state.empty()) stateless.push_back(o);
    }
    if (fresh.empty()) return;
    TdbAtomic::undo([keys = later(fresh, nested), states = later(stateless, nested)] {
        keys([](TBaseModel& o) { o.reset(); });
        states([](TBaseModel& o) { static_cast<TModelGb&>(o)._state.setValue(Tany()); });
    });
}

void TmsGb::sort(const TBaseModel& item, Sending& all) {
    if (item.onCreate()) all.creates.push_back(item._id.get());
    else if (item.onUpdate()) all.updates.push_back(item._id.get());
}

int TmsGb::keep(bool fromServer, const Items& items, const ServedItems& onServed, bool checked) const {
    if (items.empty()) return 0;
    db();
    if (!ready()) return 0;
    Sending sending;
    const int written = store(fromServer, items, onServed != nullptr, checked, sending);
    if (!sending.creates.empty() || !sending.updates.empty()) TdbAtomic::after([tms = TmsGb(_cores, 1), sending, onServed] { tms.send(sending, onServed); });
    return written;
}

/** Une seule écriture, tout ou rien. Un lot du serveur que la base refuse est coupé en deux, et ainsi de suite : seule la mauvaise ligne est laissée. */
int TmsGb::store(bool fromServer, const Items& items, bool manual, bool checked, Sending& sending) const {
    const bool nested = TdbAtomic::isOpen();
    try {
        Sending mine;
        const int written = TdbAtomic::once([&] {
            undoable(items, nested);
            const Items good = checked ? TdataChecker::check(*this, items, fromServer) : items;
            if (good.empty()) return 0;
            TdataStates states(fromServer);
            const int n = saveX(good, states);
            for (TBaseModel* o : good) if (o->saveX(fromServer, manual) == ProcessType::SERVE) sort(*o, mine);
            states.flush();
            return n;
        });
        sending.creates.insert(sending.creates.end(), mine.creates.begin(), mine.creates.end());
        sending.updates.insert(sending.updates.end(), mine.updates.begin(), mine.updates.end());
        return written;
    }
    catch (const TdbRefused& e) {
        if (!fromServer || items.size() == 1 || TdbAtomic::isOpen()) return TdbAtomic::refused(e, fromServer);
    }
    const auto half = items.begin() + static_cast<std::ptrdiff_t>(items.size() / 2);
    const int first = store(fromServer, Items(items.begin(), half), manual, checked, sending);
    return first + store(fromServer, Items(half, items.end()), manual, checked, sending);
}

int TmsGb::saveX(const Items& items, TdataStates& states) const {
    const std::vector<TdataLinks::Cited> cited = TdataLinks::cited(items);
    Items creates, updates;
    for (TBaseModel* o : items) (o->isCreated() ? updates : creates).push_back(o);
    states.create(creates);
    for (TBaseModel* o : creates) o->init();
    const int created = TdataRows::create(*this, creates);
    if (created == 0 && !creates.empty()) throw refused("enregistrement refusé");
    const int updated = TdataRows::update(*this, updates);
    if (updated == 0 && !updates.empty()) throw refused("modification refusée");
    TdataLinks::note(cited, updates);
    return created + updated;
}

/** Ces lignes seules, sans leur état ni leurs liens. Les règles du modèle valent aussi ici. */
int TmsGb::alone(const Items& items, bool create) const {
    if (items.empty()) return 0;
    db();
    if (!ready()) return 0;
    const bool nested = TdbAtomic::isOpen();
    try {
        return TdbAtomic::once([&] {
            undoable(items, nested);
            TdataChecker::check(*this, items, false);
            const int n = create ? TdataRows::create(*this, items) : TdataRows::update(*this, items);
            if (n == 0) throw refused(create ? "enregistrement refusé" : "modification refusée");
            return n;
        });
    }
    catch (const TdbRefused& e) { return TdbAtomic::refused(e); }
}

int TmsGb::createRows(const Items& items) const { return alone(items, true); }
int TmsGb::updateRows(const Items& items) const { return alone(items, false); }

/** Tout ou rien, avec ce que `onDelete` demande sur les objets qui citent ceux-ci ; interdit (RESTRICT) : rien n'est supprimé, ni marqué. */
int TmsGb::remove(bool fromServer, const Items& items) const {
    Items asked;
    for (TBaseModel* o : items) if (o->isSaved() && (fromServer || !o->onActionDelete())) asked.push_back(o);
    if (asked.empty()) return 0;
    db();
    if (!ready()) return 0;
    KeysType serving;
    try {
        TdbAtomic::once([&] {
            if (!fromServer && synced(*this)) {
                std::vector<std::shared_ptr<TBaseModel>> states;
                for (TBaseModel* o : asked) if (auto s = static_cast<TModelGb*>(o)->_state.held()) states.push_back(std::move(s));
                TdbAtomic::undo([states] { for (const auto& s : states) static_cast<Tstate&>(*s).deleted.setValue(Tany()); });
            }
            std::unique_ptr<TdataCascade> cascade = TdataCascade::follow(*this, asked, fromServer);
            if (cascade) cascade->allowed(modelClass()->name());
            Items gone;
            TdataStates marks(fromServer);
            for (TBaseModel* o : asked) switch (o->deleteX(fromServer)) {
                case ProcessType::DIRECT: gone.push_back(o); break;
                case ProcessType::SERVE: serving.push_back(o->_id.get()); break;
                default: break;
            }
            marks.flush();
            if (gone.empty()) return;
            // Un objet seulement marqué reste là jusqu'à la réponse du serveur : ce qui le cite ne bouge pas encore.
            if (cascade && gone.size() != asked.size()) cascade = TdataCascade::follow(*this, gone, fromServer);
            if (cascade) cascade->execute();
            KeysType keys;
            std::vector<std::int64_t> states;
            for (const TBaseModel* o : gone) {
                keys.push_back(o->_id.get());
                if (synced(*this)) states.push_back(static_cast<const TModelGb*>(o)->_state.dep());
            }
            if (!TdataRows::erase(*db(), name(), keys)) throw refused("suppression refusée");
            TdataRows::eraseStates(states);
            db()->notifyChange(name(), keys, false, false, true);
        });
    }
    catch (const TdbRefused& e) { return TdbAtomic::refused(e, fromServer); }
    if (!serving.empty()) TdbAtomic::after([tms = TmsGb(_cores, 1), serving] { tms.serveDelete(serving); });
    return static_cast<int>(asked.size());
}

int TmsGb::simulate(const Items& items) const {
    std::int64_t key = size();
    for (TBaseModel* o : items) o->key() = ++key;
    return static_cast<int>(items.size());
}

int TmsGb::publish(const Items& items) const {
    for (TBaseModel* o : items) {
        if (!o->isCreated()) o->init();
        TmEventBus::publish(*o);
    }
    return static_cast<int>(items.size());
}

} // namespace ai::tambo::tmodeler
