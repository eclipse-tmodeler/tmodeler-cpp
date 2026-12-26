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

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "../core/Tany.h"
#include "../core/TobGb.h"
#include "../ms/TmsGb.h"
#include "FeatureEvent.h"
#include "Optimization.h"
#include "SubProgressTracker.h"

namespace ai::tambo::tmodeler {

class TApp;
class TBaseModel;
class TFlowGb;
class TServerConfigBase;

/** Une fonctionnalité ([TFeature]) sans le type de ses objets : tout ce qui n'en dépend pas, et ce que la synchronisation lit et règle. */
class TFeatureGb : public TobGb, public std::enable_shared_from_this<TFeatureGb> {
public:
    using Objects = std::vector<std::shared_ptr<TBaseModel>>;
    /** Vrai : la réponse est là ; faux : la demande n'a pas pu partir. */
    using Told = std::function<void(bool served)>;

    TFeatureGb() = default;
    TFeatureGb(const TFeatureGb&) = delete;
    TFeatureGb& operator=(const TFeatureGb&) = delete;

    // ------------------------------------------------------------ à écrire dans la fonctionnalité
    /** Les modèles qu'elle envoie et reçoit ; le premier est celui de ses objets. */
    virtual std::vector<TmsGb> modelsMain() const { return {}; }
    /** Ceux que les premiers citent, et qui partent ou reviennent avec eux. */
    virtual std::vector<TmsGb> modelsLinked() const { return {}; }
    /** Le niveau d'optimisation : TModeler applique les réglages de ce niveau. */
    virtual Optimization optimization() const { return Optimization::NONE; }
    /** Celui du niveau d'optimisation, sinon un fichier. */
    virtual ResponseMode responseMode() const;
    /** Son adresse sur le serveur. */
    virtual std::shared_ptr<TServerConfigBase> onSync() const;
    virtual std::optional<std::string> getLoadTimer() const { return std::nullopt; }
    /** Combien de niveaux de liens partent avec les objets. */
    int resolveDepth = 3;

    // ------------------------------------------------------------ ses modèles
    /** Tous : les principaux, puis les liés ; lus une seule fois. */
    const std::vector<TmsGb>& models() const;
    /** Le premier ; lève `std::logic_error` s'il n'y en a aucun. */
    const TmsGb& mainModel() const;
    /** L'application dont la base garde le premier modèle (bande passante) ; `nullptr` si elle a été branchée seule. */
    const TApp* app() const;

    // ------------------------------------------------------------ les réglages qui valent : ceux du niveau, sinon les siens
    bool isSaveRaw() const { return levelOf(optimization()).saveRaw.value_or(saveRaw); }
    bool isFlashMode() const { return levelOf(optimization()).flashMode.value_or(flashMode); }
    int depth() const { return levelOf(optimization()).resolveDepth.value_or(resolveDepth); }

    // ------------------------------------------------------------ où elle en est
    /** Reçoit chaque étape, sur le fil de l'écran ; rien : plus personne. */
    TFeatureGb& observer(FeatureObserver block);
    /** Annonce une étape. */
    void publish(Stage stage, std::optional<int> subProgress = std::nullopt, std::optional<std::string> message = std::nullopt, std::optional<std::string> error = std::nullopt);
#ifndef emit                                                // Qt en fait un mot à lui : y écrire `publish`
    template <class... A>
    void emit(Stage stage, A&&... more) { publish(stage, std::forward<A>(more)...); }
#endif
    /** La lecture de cette réponse commence ; puis chaque lot lu fait avancer l'étape. */
    void parsing(const std::string& data);
    void updater(const TBaseModel& input);
    void update(const std::vector<TBaseModel*>& inputs);

    // ------------------------------------------------------------ ce qui part
    /** Les objets donnés par `inject`, pour ce modèle. */
    virtual Objects getItems(const TmsGb& model) const;
    virtual void clearItems();
    /** Les paramètres de la demande : ceux donnés par `inject`, et `t_cmd_<modèle du serveur>` pour chaque requête. */
    virtual void getParams(std::map<std::string, std::string>& params);
    /** Ce qui part au serveur, écrit par la synchronisation : ces objets du premier modèle, et ceux donnés par `inject`. */
    virtual std::string data(const std::vector<TBaseModel*>& firstMainInstances);
    using TobGb::data;
    /** Les objets dont les fichiers partent aussi, notés par la synchronisation. */
    std::vector<Objects> mediasItemsList;
    /** Vrai pendant l'envoi : la demande part même si aucun objet n'est à envoyer. */
    std::atomic<bool> forcePush{ false };

    // ------------------------------------------------------------ ce qui revient
    /** Les objets rendus par le serveur pour ce modèle, par leur clé locale : noté par la synchronisation, lu par `flow(…)`. */
    void received(const TmsGb& model, KeysType keys);
    /** Enregistre la donnée portée par ce signal ; [result] reçoit vrai s'il faut la demander au serveur. */
    void handleNotification(TBaseModel& notif, const std::function<void(bool pull)>& result);

protected:
    /** Le nom du paramètre qui porte l'objet donné seul à `inject`. */
    std::string metaDataLabel = "t_meta";
    /** Une requête donnée à `inject` est écrite tout de suite ; sinon, au moment de l'envoi. */
    bool saveRaw = true;
    /** Les objets partent dans la demande elle-même, sans attendre d'être marqués comme envoyés. */
    bool flashMode = true;

    /** Ces objets partent avec la demande. */
    virtual void inject(const Objects& items);
    /** Cette requête part avec la demande ; la première donnée pour un modèle est gardée. */
    virtual void injectQuery(const TmsGb& query);
    /** Un paramètre de plus, déjà en texte ; le dernier donné remplace celui du même nom. */
    virtual void param(const std::string& label, const std::string& value);

    /** Prend une place du réseau, lance [work] sur un fil de travail, et rend sa réponse sur le fil de l'écran. */
    void start(std::function<void(Told done)> work, Told result);
    /** Envoie ces objets ; la réponse remplit [flow]. Rend faux tout de suite si le modèle n'a pas de table. */
    void push(const Objects& items, const std::shared_ptr<TFlowGb>& flow, Told result);
    /** Fait cette demande (la requête de [query]) ; [pull] : seulement ce qui a changé depuis la dernière fois. */
    void ask(bool pull, const TmsGb& query, const std::shared_ptr<TFlowGb>& flow, Told result);

    /** Le flux déjà rendu pour ce modèle ; et celui à garder pour la prochaine fois, réglé sur ce que le serveur a rendu. */
    std::shared_ptr<TFlowGb> flowOf(const TmsGb& model) const;
    void keep(const TmsGb& model, const std::shared_ptr<TFlowGb>& flow);

private:
    std::shared_ptr<TFeatureGb> self();
    /** L'étape « commencée » ; faux, et c'est dit à [result], si le modèle n'a pas de table. */
    bool begun(const Told& result);
    void refresh(bool pull, const TmsGb& query, const std::shared_ptr<TFlowGb>& flow, Told result);
    void progress(std::size_t read);
    static void fill(TFlowGb& flow, const KeysType& keys);

    mutable std::mutex _lock;
    mutable std::once_flag _once;
    mutable std::vector<TmsGb> _models;
    FeatureObserver _observer;
    std::unique_ptr<SubProgressTracker> _tracker;
    /** Par table : les objets donnés, les requêtes, ce qui est revenu et ses flux. */
    std::map<std::string, Objects> _items;
    std::map<std::string, TmsGb> _queries;
    std::map<std::string, KeysType> _received;
    std::map<std::string, std::shared_ptr<TFlowGb>> _flows;
    std::map<std::string, std::string> _params;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::feature {
    using ::ai::tambo::tmodeler::TFeatureGb;
}
