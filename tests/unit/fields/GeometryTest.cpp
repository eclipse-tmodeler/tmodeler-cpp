/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <gtest/gtest.h>

#include <field/utils/geometry/GeoBuilder.h>
#include <field/utils/geometry/Geometry.h>

using namespace ai::tambo::tmodeler;

/* Les formes seules, sans base. */

namespace {
const Rect carre(Spot(0, 0), Spot(10, 0), Spot(10, 10), Spot(0, 10));

template <class F>
std::string erreur(F f) {
    try { f(); } catch (const std::exception& e) { return e.what(); }
    return "";
}
} // namespace

TEST(GeometryTest, chaqueFormeSEcritEtSeRelit) {
    EXPECT_EQ(Spot(9.7, 4.05).toString(), "POINT(9.7 4.05)");
    EXPECT_EQ(Line(Spot(0, 0), Spot(0, 5), Spot(5, 5)).toString(), "LINESTRING(0.0 0.0, 0.0 5.0, 5.0 5.0)");
    const std::string triangle = "POLYGON((0.0 0.0, 4.0 0.0, 0.0 3.0, 0.0 0.0))";
    EXPECT_EQ(Polygon(Spot(0, 0), Spot(4, 0), Spot(0, 3)).toString(), triangle) << "le contour est fermé tout seul";
    const MultiPolygon m(Polygon(Spot(0, 0), Spot(4, 0), Spot(0, 3)), Polygon(Spot(5, 5), Spot(6, 5), Spot(5, 6)));
    EXPECT_EQ(m.toString(), "MULTIPOLYGON(((0.0 0.0, 4.0 0.0, 0.0 3.0, 0.0 0.0)), ((5.0 5.0, 6.0 5.0, 5.0 6.0, 5.0 5.0)))");
    for (const std::string& s : { std::string("POINT(9.7 4.05)"), std::string("POINT(-9.25 0.0)"), std::string("LINESTRING(0.0 0.0, 0.0 5.0, 5.0 5.0)"), triangle, m.toString() })
        EXPECT_EQ(TGeo::fromString(s).toString(), s);
    EXPECT_EQ(TGeo::fromString("POINT(9.7 4.05)").asSpot(), Spot(9.7, 4.05));
    EXPECT_EQ(TGeo::fromString(m.toString()).asMultiPolygon().get(1).get(1), Spot(6, 5));
}

TEST(GeometryTest, unTexteQuiNEstPasUneFormeEstRefuse) {
    for (const std::string& s : { std::string("CERCLE(1 2)"), std::string("POINT(a b)"), std::string("POINT(1.0)"), std::string() })
        EXPECT_EQ(erreur([&] { TGeo::fromString(s); }), "Unsupported or malformed geometry string: " + s);
}

TEST(GeometryTest, uneFormeRedevientSaClasse) {
    const TGeo g = Line(Spot(0, 0), Spot(3, 4));
    EXPECT_TRUE(g.isLine());
    EXPECT_EQ(g.asLine().length(), 5);
    EXPECT_EQ(erreur([&] { (void)g.asSpot(); }), "TGeo: not a Spot");
    EXPECT_EQ(erreur([&] { (void)g.asPolygon(); }), "TGeo: not a Polygon");
    const TGeo r = carre;
    EXPECT_TRUE(r.isRect());
    EXPECT_EQ(r.asRect().area(), 100);
    EXPECT_FALSE(TGeo(Polygon(Spot(0, 0), Spot(4, 0), Spot(0, 3))).isRect());
}

TEST(GeometryTest, leCadreDUneForme) {
    const Rect b = Line(Spot(2, 7), Spot(-1, 3), Spot(5, 4)).bound();
    EXPECT_EQ(b.xmin(), -1);
    EXPECT_EQ(b.xmax(), 5);
    EXPECT_EQ(b.ymin(), 3);
    EXPECT_EQ(b.ymax(), 7);
    EXPECT_EQ(b.gravity(), Spot(2, 5));
    EXPECT_EQ(Spot(3, 4).bound().gravity(), Spot(3, 4));
    EXPECT_EQ(MultiPolygon(Polygon(Spot(0, 0), Spot(4, 0), Spot(0, 3)), Polygon(Spot(5, 5), Spot(6, 5), Spot(5, 6))).bound().xmax(), 6);
    EXPECT_EQ(erreur([] { (void)Line().bound(); }), "Cannot compute bound of empty location");
}

TEST(GeometryTest, unRectangleContientOuTouche) {
    EXPECT_TRUE(carre.contains(Spot(5, 5)));
    EXPECT_FALSE(carre.contains(Spot(11, 5)));
    EXPECT_TRUE(carre.cross(Line(Spot(8, 8), Spot(20, 20))));
    EXPECT_FALSE(carre.contains(Line(Spot(8, 8), Spot(20, 20))));
    EXPECT_FALSE(carre.cross(Line(Spot(12, 0), Spot(20, 9))));
    EXPECT_EQ(erreur([] { Rect(Spot(0, 0), Spot(10, 1), Spot(10, 10), Spot(0, 10)); }), "Two consecutive points are not axis-aligned");
}

TEST(GeometryTest, leLongDUneLigne) {
    const Line route(Spot(0, 0), Spot(10, 0), Spot(10, 10));
    EXPECT_EQ(route.length(), 20);
    EXPECT_EQ(route.projection(Spot(4, 3)), Spot(4, 0));
    EXPECT_EQ(route.distance(Spot(4, 3)), 3);
    const Line longue(Spot(0, 0), Spot(10, 0), Spot(10, 10), Spot(20, 10));
    EXPECT_EQ(longue.sub(Spot(4, 3), Spot(12, 11)).toString(), "LINESTRING(4.0 0.0, 10.0 0.0, 12.0 10.0)") << "comme en Kotlin : le dernier coin laisse sa place à l'arrivée";
    EXPECT_EQ(longue.sub(Spot(12, 11), Spot(4, 3)).toString(), "LINESTRING(12.0 10.0, 10.0 0.0, 4.0 0.0)") << "dans l'autre sens";
    EXPECT_EQ(route.sub(Spot(6, 1), Spot(2, 1)).toString(), "LINESTRING(6.0 0.0, 2.0 0.0)") << "sur le même segment";
}

TEST(GeometryTest, uneLigneSeModifiePointParPoint) {
    Line l(Spot(0, 0), Spot(1, 1));
    l.add(Spot(2, 2), Spot(3, 3));
    l.add(0, Spot(-1, -1));
    l.remove(1);
    l.set(1, Spot(9, 9));
    l.last().label = "fin";
    EXPECT_EQ(l.toString(), "LINESTRING(-1.0 -1.0, 9.0 9.0, 2.0 2.0, 3.0 3.0)");
    EXPECT_EQ(l.get(3).label, "fin");
    l.clear();
    EXPECT_TRUE(l.isNull());
}

TEST(GeometryTest, elargirRendUneCopie) {
    const Spot ici(9.7, 4.05);
    EXPECT_EQ(ici.buffered(0.5).toString(), "ST_Buffer(ST_GeomFromText('POINT(9.7 4.05)', 4326), 0.5)");
    EXPECT_EQ(ici.toString(), "POINT(9.7 4.05)");
}

TEST(GeometryTest, unTexteGeoJson) {
    const GeoBuilder b;
    EXPECT_EQ(b.build(R"({"geometry": {"type": "Point", "coordinates": [9.7, 4.05]}})").toString(), "POINT(9.7 4.05)");
    EXPECT_EQ(b.build(R"({"geometry": {"type": "LineString", "coordinates": [[0, 0], [0, 5]]}})").toString(), "LINESTRING(0.0 0.0, 0.0 5.0)");
    const std::string ouvert = R"({"zone": {"genre": "polygon", "points": [[[0, 0], [4, 0], [0, 3]]]}})";
    EXPECT_EQ(b.build(ouvert, "zone.genre", "zone.points").toString(), "POLYGON((0.0 0.0, 4.0 0.0, 0.0 3.0, 0.0 0.0))") << "fermé tout seul, écrit autrement";
    EXPECT_EQ(b.build(R"({"geometry": {"type": "MultiPolygon", "coordinates": [[[[0, 0], [4, 0], [0, 3], [0, 0]]], [[[5, 5], [6, 5], [5, 6]]]]}})").asMultiPolygon().size(), 2);
    EXPECT_EQ(b.build("[[[0, 0], [4, 0], [0, 3]]]", "", "").toString(), "POLYGON((0.0 0.0, 4.0 0.0, 0.0 3.0, 0.0 0.0))") << "les coordonnées seules";
    EXPECT_EQ(b.build("[4.05, 9.7]", "", "", true, CoordOrder::LON_LAT, CoordOrder::LAT_LON, TGeo::Type::Spot).asSpot(), Spot(9.7, 4.05)) << "latitude d'abord";
    EXPECT_EQ(b.build("POINT(9.7 4.05)").asSpot(), Spot(9.7, 4.05)) << "un texte WKT";
    EXPECT_EQ(erreur([&] { b.build(R"({"geometry": {"coordinates": [1, 2]}})"); }), "Geometry type not found at path: geometry.type");
    EXPECT_EQ(erreur([&] { b.build(R"({"geometry": {"type": "Point"}})"); }), "Coordinates not found at path: geometry.coordinates");
    EXPECT_EQ(erreur([&] { b.build(R"({"geometry": {"type": "Circle", "coordinates": [1, 2]}})"); }), "Unsupported geometry type: CIRCLE");
}
