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

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../../core/Tany.h"
#include "../../core/Tattr.h"
#include "../operation/Tx.h"
#include "TF.h"
#include "TFtype.h"
#include "Trule.h"

namespace ai::tambo::tmodeler {

class ListFieldGb;
class ModelFieldGb;
class TSecure;
class TtableField;

/**
 * Ce qu'on écrit à côté d'un champ : `TextField().len(30).unique().check(…)`. Rangé à part : un champ sans réglage n'en
 * porte pas, et ses copies se le partagent.
 */
struct Tsettings {
    TFconstraints constraints;
    TF onDelete = TF::NONE;
    int maxLen = -1;
    Tany defaults;
    std::vector<Trule> rules;
    std::shared_ptr<const TSecure> secure;
    /** Le destinataire de la prochaine écriture d'un champ chiffré. */
    std::string to;
    /** Une date sans heure. */
    bool dateOnly = false;
    /** Copie marquée par `sum()`, `avg()`, `distance()`… : le calcul demandé, et le champ d'origine. */
    Top aggr = Top::NONE;
    std::string script;
    const BaseField* source = nullptr;
    /** Ce qu'un type de champ ajoute : les limites d'un fichier, les codes d'une énumération, le type d'une géométrie. */
    std::shared_ptr<const void> more;
};

/** La base de tout champ : son nom, ses réglages, et la valeur telle que sa colonne la garde. */
class BaseField : public Tfields {
public:
    static constexpr std::int64_t NULL_INT = std::numeric_limits<std::int64_t>::min();
    static constexpr double NULL_FLOAT = std::numeric_limits<double>::lowest();
    static constexpr const char* NULL_STRING = "";

    ~BaseField() override = default;

    // ------------------------------------------------------------ qui il est
    const std::string& name() const;
    const Tattr* attr() const { return _attr; }
    /** Un champ que TModeler ajoute à tout modèle, pour lui-même. */
    bool isCoreField() const { return isCore(name()); }
    static bool isCore(const std::string& name) { return name == "_state" || name == "state" || name == "linkers" || name == "meta"; }
    /** Le type de sa colonne ; pour un champ chiffré, un texte. */
    TFtype getType() const { return _secured ? TFtype::TEXT : _type; }
    /** Le type de sa valeur, en clair. */
    TFtype kind() const { return _type; }
    int getMaxLen() const { return settings().maxLen; }
    const TFconstraints& getConstraints() const { return settings().constraints; }
    TF getOnDelete() const { return settings().onDelete; }
    const Tany& getDefault() const { return settings().defaults; }
    const std::vector<Trule>& rules() const { return settings().rules; }
    /** La classe que cite un lien ; `nullptr` pour les autres champs. */
    virtual const Tclass* getTargetModel() const { return nullptr; }
    virtual std::string getTargetField() const { return ""; }
    virtual bool isJson() const { return false; }
    virtual bool isGeo() const { return false; }
    /** Un nombre : ses valeurs s'additionnent. */
    virtual bool isNumeric() const { return false; }
    /** Un fichier : photo, son, vidéo, document. */
    virtual bool isMedia() const { return false; }
    bool isSecure() const { return _secured; }
    /** Ce champ, si c'est un lien ; si c'est une liste de liens. */
    virtual const ModelFieldGb* link() const { return nullptr; }
    virtual const ListFieldGb* links() const { return nullptr; }

    /** Son objet suit-il ses liens, et sur combien de niveaux ? Un lien le retient ; les autres champs n'ont rien à en faire. */
    virtual void linked(bool /*enabled*/, int /*left*/) {}

    /** Ce que sa colonne a de particulier : le type d'une géométrie. */
    virtual void describe(TtableField& /*column*/) const {}

    /** Comment sa valeur entre dans la base, et comment elle en sort : une géométrie passe par une fonction. */
    virtual std::string toSql() const { return "?"; }
    virtual std::string fromSql(const std::string& column) const { return column; }
    const Tsettings& settings() const;

    // ------------------------------------------------------------ ce qu'il contient
    /** La valeur telle que la colonne la garde : booléen 1/0, date en texte, énumération par son code, lien par sa clé. */
    const Tany& getValue() const { return _value; }
    /** La même, déchiffrée si le champ est chiffré ; rien si on n'a pas le droit de la lire. */
    Tany clearValue() const { return _secured ? opened("") : _value; }
    /** Reçoit une valeur de la base ou d'un JSON, et la ramène au type de sa colonne. */
    virtual void setValue(Tany v) { _value = std::move(v); }
    /** La même chose, quand elle vient d'être lue dans la base. */
    virtual void loaded(Tany v) { setValue(std::move(v)); }
    virtual bool exists() const { return !absent(_value); }
    virtual bool empty() const;
    /** Vidé exprès (`x.note = nullptr`) : le prochain enregistrement vide aussi la colonne. Une valeur seulement absente n'efface rien. */
    bool cleared() const { return _cleared; }
    void cleared(bool v) { _cleared = v; }
    /** Vide le champ, exprès : ce que fait `x.note = nullptr`. */
    void blank() { setValue(Tany()); _cleared = true; }
    virtual void clear() { blank(); }

    // ------------------------------------------------------------ dans une requête
    Tx isNull() const { return Tx(this, Top::IsNull); }
    Top aggr() const { return _conf ? _conf->aggr : Top::NONE; }
    bool hasAggr() const { return aggr() != Top::NONE; }
    const BaseField* source() const { return _conf ? _conf->source : nullptr; }
    const std::string& script() const { return settings().script; }
    std::vector<const BaseField*> parts() const override { return { this }; }
    /** Écrit par `TF(name)`. */
    Tentry operator>>(const char* k) { return { k, this }; }

protected:
    explicit BaseField(TFtype type) : _type(type) {}
    /** Une copie garde le nom et les réglages ; elle n'est dans aucun objet tant que `Treflector::bind` ne l'a pas dit. */
    BaseField(const BaseField& o) : Tfields(o), _attr(o._attr), _conf(o._conf), _value(o._value), _type(o._type), _cleared(o._cleared), _secured(o._secured) {}
    BaseField(BaseField&& o) noexcept
        : _attr(o._attr), _conf(o._conf), _value(std::move(o._value)), _type(o._type), _cleared(o._cleared), _secured(o._secured) {}
    /** Copie la valeur, jamais les réglages ni le nom : `a.city = b.city`. */
    BaseField& operator=(const BaseField& o);
    BaseField& operator=(BaseField&& o) noexcept;

    /** Les réglages, pour les changer : une copie à soi, dès qu'ils sont partagés. */
    Tsettings& edit();
    /** Fait de [f], une copie, le calcul [op] du champ [from]. */
    static void mark(BaseField& f, const BaseField& from, Top op, std::string script = "");
    /** Une valeur donnée par l'application, en clair. */
    void assign(Tany v);
    /** Chiffre ce champ avec ce système. */
    void seal(std::shared_ptr<const TSecure> scheme);
    /** La valeur en clair pour ce lecteur (vide : le nœud connecté) ; rien s'il n'a pas le droit de lire. */
    Tany opened(const std::string& reader) const;

    /** Son objet entier est en train d'être copié, avec toutes ses valeurs. */
    bool whole(const BaseField& o) const;

    const Tattr* _attr = nullptr;
    std::shared_ptr<Tsettings> _conf;
    Tany _value;
    TFtype _type;
    bool _cleared = false;
    bool _secured = false;

private:
    friend class Treflector;
    /** Il est à sa place dans un objet, et `_attr` le décrit. */
    bool _bound = false;
};

/** Deux champs pris ensemble, pour une règle d'unicité. */
Tgroup operator&&(const BaseField& a, const BaseField& b);

// D'un champ à un autre : deux colonnes de la requête, ou la valeur de [b] si son objet n'en fait pas partie.
inline Tx operator==(const BaseField& a, const BaseField& b) { return Tx(&a, Top::Equal, b); }
inline Tx operator!=(const BaseField& a, const BaseField& b) { return Tx(&a, Top::NotEqual, b); }
inline Tx operator>(const BaseField& a, const BaseField& b) { return Tx(&a, Top::GreaterThan, b); }
inline Tx operator<(const BaseField& a, const BaseField& b) { return Tx(&a, Top::LessThan, b); }
inline Tx operator>=(const BaseField& a, const BaseField& b) { return Tx(&a, Top::GreaterThanEqual, b); }
inline Tx operator<=(const BaseField& a, const BaseField& b) { return Tx(&a, Top::LessThanEqual, b); }

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::base {
    using ::ai::tambo::tmodeler::BaseField;
}
