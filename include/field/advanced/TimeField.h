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

#include <chrono>
#include <optional>
#include <string>

#include "../../core/Ttime.h"
#include "../base/TField.h"

namespace ai::tambo::tmodeler {

/**
 * Un jour et une heure : `TimeField start;`. Le jour seul : `TimeField birthday = TimeField().format(TF::DATE);`.
 * La colonne garde le texte `2026-07-14T16:46:25`, le même qu'en Kotlin.
 */
class TimeField : public TField<TimeField, LocalDateTime> {
public:
    enum class Format { DATE, DATETIME };
    enum class Unit { YEAR, MONTH, DAY, HOUR, MINUTE, SECOND, MICROSECOND };
    /** RAW et DOCUMENT : `2026-07-14 16:46:25` ; CHAT : `16:46`, « Hier » ; SOCIAL : « Il y a 5 min » ; CALENDAR : « Aujourd'hui », « Demain ». */
    enum class Context { RAW, DOCUMENT, CHAT, SOCIAL, CALENDAR };

    TimeField() : TField(TFtype::TEXT) {}
    using TField::operator=;
    using TField::defaults;
    using TField::set;

    TimeField& format(Format f) { edit().dateOnly = f == Format::DATE; return *this; }
    TimeField& format(TF f) { return format(f == TF::DATE ? Format::DATE : Format::DATETIME); }
    /** Accepté pour les anciens programmes ; sans effet : la date de chaque enregistrement est dans `state`. */
    TimeField& autoUpdate(TF) { return *this; }
    TimeField& defaults(TF) { return *this; }

    Tany column(const LocalDateTime& v) const { return Tany(settings().dateOnly ? v.date() : v.toString()); }
    Tany column(std::chrono::system_clock::time_point v) const { return column(LocalDateTime::of(v)); }
    /** Un texte lisible est remis au format de la colonne ; un autre reste tel quel : il ne trouvera rien. */
    Tany column(const std::string& text) const;
    Tany column(const char* text) const { return text ? column(std::string(text)) : Tany(); }
    LocalDateTime fromColumn(const Tany& cell) const;
    void setValue(Tany v) override;
    using TField::exists;
    /** Faux aussi quand le texte de la base n'est pas une date. */
    bool exists() const override;
    bool empty() const override { return !exists(); }
    /** Un texte illisible vide le champ. */
    void set(const std::string& text);
    void set(const char* text) { if (text) set(std::string(text)); else blank(); }

    // ------------------------------------------------------------ l'heure
    static LocalDateTime now() { return LocalDateTime::now(); }
    /** L'heure universelle, la même sur tous les appareils ; [now] donne celle de l'appareil. */
    static LocalDateTime utc() { return LocalDateTime::utc(); }
    std::chrono::system_clock::time_point time() const { return get().instant(); }
    TimeField& addHours(int v) { set(get().plusHours(v)); return *this; }
    TimeField& subHours(int v) { set(get().minusHours(v)); return *this; }
    TimeField& addMinutes(int v) { set(get().plusMinutes(v)); return *this; }
    TimeField& subMinutes(int v) { set(get().minusMinutes(v)); return *this; }
    using TField::operator-;
    /** Le temps écoulé entre deux dates, en secondes. */
    std::chrono::duration<double> operator-(const TimeField& other) const { return get() - other.get(); }
    int getYear() const { return get().year; }
    int getMonth() const { return get().month; }
    int getDay() const { return get().day; }
    int getHour() const { return get().hour; }
    int getMinute() const { return get().minute; }
    int getSecond() const { return get().second; }
    static double time2sec(std::chrono::duration<double> v) { return static_cast<double>(std::chrono::duration_cast<std::chrono::seconds>(v).count()); }

    // ------------------------------------------------------------ pour l'afficher
    std::string toString() const { return toString(Unit::YEAR, Unit::SECOND); }
    std::string toString(Unit min, Unit max = Unit::SECOND, Context context = Context::RAW) const;
    std::string toString(Context context) const { return toString(Unit::YEAR, Unit::SECOND, context); }
    /** `16:46` aujourd'hui, `14/7 16:46` un autre jour, ` - - - ` sans date. */
    static std::string toString(const std::optional<LocalDateTime>& time);

private:
    std::string absolute(const LocalDateTime& t, Unit min, Unit max) const;
};

} // namespace ai::tambo::tmodeler

namespace ai::tambo::tmodeler::field::advanced {
    using ::ai::tambo::tmodeler::TimeField;
}
