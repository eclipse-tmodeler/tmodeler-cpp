/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */
#include "field/operation/Tx.h"

#include <algorithm>
#include <cctype>

#include "core/TobGb.h"
#include "field/base/BaseField.h"

namespace ai::tambo::tmodeler {

const char* opToString(Top op) {
    switch (op) {
        case Top::GreaterThan: return ">";
        case Top::LessThan: return "<";
        case Top::Equal: return "=";
        case Top::NotEqual: return "!=";
        case Top::In: return "IN";
        case Top::Like: return "LIKE";
        case Top::GreaterThanEqual: return ">=";
        case Top::LessThanEqual: return "<=";
        case Top::Between: return "BETWEEN";
        case Top::IsNull: return "IS NULL";
        case Top::And: return " AND ";
        case Top::Or: return " OR ";
        case Top::Not: return " NOT ";
        case Top::Asc: return "ASC";
        case Top::Desc: return "DESC";
        case Top::GroupBy: return " GROUP BY ";
        case Top::Max: return "MAX";
        case Top::Min: return "MIN";
        case Top::Avg: return "AVG";
        case Top::Sum: return "SUM";
        case Top::Count: return "COUNT";
        case Top::CountDistinct: return "COUNT(DISTINCT";
        case Top::ST_Equals: return "ST_Equals";
        case Top::ST_Contains: return "ST_Contains";
        case Top::ST_Within: return "ST_Within";
        case Top::ST_Intersects: return "ST_Intersects";
        case Top::MbrIntersects: return "MbrIntersects";
        case Top::ST_Touches: return "ST_Touches";
        case Top::ST_Overlaps: return "ST_Overlaps";
        case Top::ST_Crosses: return "ST_Crosses";
        case Top::ST_Disjoint: return "ST_Disjoint";
        case Top::ST_Distance: return "ST_Distance";
        case Top::ST_Length: return "ST_Length";
        case Top::ST_Area: return "ST_Area";
        case Top::ST_Perimeter: return "ST_Perimeter";
        case Top::ST_NumPoints: return "ST_NumPoints";
        case Top::ST_Dimension: return "ST_Dimension";
        case Top::ST_GeometryType: return "ST_GeometryType";
        case Top::ST_IsClosed: return "ST_IsClosed";
        case Top::ST_X: return "ST_X";
        case Top::ST_Y: return "ST_Y";
        case Top::ST_Azimuth: return "ST_Azimuth";
        case Top::ST_Buffer: return "ST_Buffer";
        case Top::ST_Intersection: return "ST_Intersection";
        default: return "";
    }
}

Tx::Tx(const BaseField* f, Top o, Tany v) : field(f), attr(f ? f->attr() : nullptr), op(o), value(std::move(v)) {
    if (f && f->source()) {             // `o.total.sum()` : une copie marquée du champ
        aggr = f->aggr();
        script = f->script();
        field = f->source();
    }
}

Tx::Tx(const BaseField* f, Top o, const BaseField& v) : Tx(f, o, v.getValue()) { other = v.source() ? v.source() : &v; }

Tx::Tx(const BaseField* f, Top o, std::vector<Tany> v) : Tx(f, o) { values = std::move(v); }

Tx operator&&(Tx a, Tx b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    Tx x;
    x.op = Top::And;
    x.v1 = std::make_shared<const Tx>(std::move(a));
    x.v2 = std::make_shared<const Tx>(std::move(b));
    return x;
}

Tx operator||(Tx a, Tx b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    Tx x;
    x.op = Top::Or;
    x.v1 = std::make_shared<const Tx>(std::move(a));
    x.v2 = std::make_shared<const Tx>(std::move(b));
    return x;
}

Tx operator!(Tx a) {
    if (a.empty()) return a;
    Tx x;
    x.op = Top::Not;
    x.v1 = std::make_shared<const Tx>(std::move(a));
    return x;
}

bool Tx::isGeoOp() const { return !geoValue.empty() && (op == Top::MbrIntersects || opToString().compare(0, 3, "ST_") == 0); }

std::string Tx::column() const {
    if (!script.empty()) {
        const std::size_t at = script.find('%');
        return at == std::string::npos ? script : script.substr(0, at) + fieldKey + script.substr(at + 1);
    }
    if (aggr == Top::NONE) return fieldKey;
    if (aggr == Top::CountDistinct) return "COUNT(DISTINCT " + fieldKey + ")";
    return std::string(::ai::tambo::tmodeler::opToString(aggr)) + "(" + fieldKey + ")";
}

std::string Tx::toScript() const {
    if (op == Top::Not) return opToString() + "(" + (v1 ? v1->toScript() : "") + ")";
    if (op == Top::And || op == Top::Or) return "(" + (v1 ? v1->toScript() : "") + opToString() + (v2 ? v2->toScript() : "") + ")";
    if (isGeoOp()) return op == Top::ST_DWithin ? "" : " " + opToString() + "(" + fieldKey + ", " + geoValue + ") ";
    if (op == Top::In) {
        if (values.empty()) return "1 = 0";             // `IN ()` n'existe pas partout
        std::string r = fieldKey + " IN (";
        for (std::size_t i = 0; i < values.size(); i++) r += (i ? ", " : "") + sqlLiteral(values[i]);
        return r + ")";
    }
    std::string r = op == Top::IsNull ? fieldKey : column();
    if (op == Top::GroupBy || op == Top::NONE) return r;
    r += " " + opToString() + " ";
    if (op == Top::IsNull || op == Top::Asc || op == Top::Desc) return r;
    return r + (valueKey.empty() ? sqlLiteral(value) : valueKey);
}

Tx Tx::map(const std::function<void(Tx&)>& f) const {
    Tx x = *this;
    if (v1) x.v1 = std::make_shared<const Tx>(v1->map(f));
    if (v2) x.v2 = std::make_shared<const Tx>(v2->map(f));
    if (!v1 && !v2) f(x);
    return x;
}

Tx Tx::on(const std::string& table) const {
    return map([&](Tx& x) {
        if (x.field) x.fieldKey = table + "." + x.field->name();
        if (x.other) x.valueKey = table + "." + x.other->name();
    });
}

std::vector<Tx> Tx::parts() const {
    if (op != Top::And) return { *this };
    std::vector<Tx> r;
    for (const auto& side : { v1, v2 }) if (side) for (Tx& x : side->parts()) r.push_back(std::move(x));
    return r;
}

std::vector<const BaseField*> Tx::fields() const {
    std::vector<const BaseField*> all;
    const std::function<void(const Tx&)> visit = [&](const Tx& x) {
        for (const BaseField* f : { x.field, x.other }) if (f && std::find(all.begin(), all.end(), f) == all.end()) all.push_back(f);
        if (x.v1) visit(*x.v1);
        if (x.v2) visit(*x.v2);
    };
    visit(*this);
    return all;
}

// ---------------------------------------------------------------- jugée en mémoire

Tany stored(TFtype type, const Tany& v) {
    if (type == TFtype::INTEGER || type == TFtype::REAL) return asNumber(v);
    if ((type == TFtype::TEXT || type == TFtype::VARCHAR) && (v.index() == 1 || v.index() == 2)) return Tany(cellText(v));
    return v;
}

namespace {

/** Un côté de « et » / « ou » ; une condition vide ne demande rien ([neutral]). */
std::optional<bool> side(const std::shared_ptr<const Tx>& x, const Tx::Read& read, bool neutral) {
    return !x || x->empty() ? std::optional<bool>(neutral) : x->test(read);
}

bool isNumber(const BaseField& f) { return f.kind() == TFtype::INTEGER || f.kind() == TFtype::REAL; }

} // namespace

std::optional<bool> Tx::test(const Read& read) const {
    if (op == Top::And) {
        const auto a = side(v1, read, true);
        if (a == false) return false;
        const auto b = side(v2, read, true);
        if (b == false) return false;
        return a && b ? std::optional<bool>(true) : std::nullopt;
    }
    if (op == Top::Or) {
        const auto a = side(v1, read, false);
        if (a == true) return true;
        const auto b = side(v2, read, false);
        if (b == true) return true;
        return a && b ? std::optional<bool>(false) : std::nullopt;
    }
    if (op == Top::Not) {
        const auto a = v1 ? v1->test(read) : std::nullopt;
        return a ? std::optional<bool>(!*a) : std::nullopt;
    }
    return !field || isGeo() || aggr != Top::NONE ? std::nullopt : single(read);
}

std::optional<bool> Tx::test() const {
    return test([](const BaseField& f, const std::string&) { return f.getValue(); });
}

std::optional<bool> Tx::single(const Read& read) const {
    const TFtype kind = field->kind();
    const Tany a = stored(kind, read(*field, fieldKey));
    if (op == Top::IsNull) return absent(a);
    if (op == Top::In) {
        if (values.empty()) return false;
        if (absent(a)) return std::nullopt;
        bool hole = false;
        for (const Tany& v : values) {
            const Tany b = stored(kind, v);
            if (absent(b)) hole = true;
            else if (compareCells(a, b) == 0) return true;
        }
        return hole ? std::nullopt : std::optional<bool>(false);
    }
    const Tany b = other ? stored(other->kind(), read(*other, valueKey)) : stored(kind, value);
    if (absent(a) || absent(b)) return std::nullopt;
    if (op == Top::Like) return likeText(cellText(a), cellText(b));
    const int c = other && isNumber(*field) != isNumber(*other) ? compareCells(asNumber(a), asNumber(b)) : compareCells(a, b);
    switch (op) {
        case Top::Equal: return c == 0;
        case Top::NotEqual: return c != 0;
        case Top::GreaterThan: return c > 0;
        case Top::LessThan: return c < 0;
        case Top::GreaterThanEqual: return c >= 0;
        case Top::LessThanEqual: return c <= 0;
        default: return std::nullopt;
    }
}

// ---------------------------------------------------------------- dite en clair

std::string Tx::listed() const {
    std::string r = "(";
    for (std::size_t i = 0; i < values.size(); i++) r += (i ? ", " : "") + spokenCell(values[i]);
    return r + ")";
}

std::string Tx::spoken() const { return other ? other->name() : spokenCell(value); }

std::string Tx::readable() const {
    const std::string name = field ? field->name() : "";
    switch (op) {
        case Top::And: return "(" + (v1 ? v1->readable() : "") + " et " + (v2 ? v2->readable() : "") + ")";
        case Top::Or: return "(" + (v1 ? v1->readable() : "") + " ou " + (v2 ? v2->readable() : "") + ")";
        case Top::Not:
            if (v1 && v1->op == Top::IsNull) return v1->field->name() + " présent";
            if (v1 && v1->op == Top::In) return v1->field->name() + " hors de " + v1->listed();
            return "non " + (v1 ? v1->readable() : "");
        case Top::IsNull: return name + " absent";
        case Top::In: return name + " parmi " + listed();
        case Top::Like: return name + " comme " + spoken();
        default: return name + " " + opToString() + " " + spoken();
    }
}

std::pair<std::string, std::string> splitOrder(const std::string& text) {
    std::string t = text;
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
    for (const std::string way : { " ASC", " DESC" }) {
        if (t.size() < way.size()) continue;
        std::string end = t.substr(t.size() - way.size());
        for (char& c : end) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        if (end == way) return { t.substr(0, t.size() - way.size()), way.substr(1) };
    }
    return { t, "ASC" };
}

} // namespace ai::tambo::tmodeler
