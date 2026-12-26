/*
 * Copyright (c) 2026 TAMBO ai and others
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * https://www.eclipse.org/legal/epl-2.0/
 *
 * SPDX-License-Identifier: EPL-2.0
 */

#include <future>

#include <scheduler/TFlow.h>
#include "support/TestApp.h"

using namespace essais;

/*
 * `TFlow` : charger une liste PAR LOTS et dire à l'écran où elle en est. Toute liste d'écran se charge ainsi, jamais avec `all()`.
 * Les données : 5 livres, « L1 » à « L5 ».
 */
class TFlowTest : public TModelerTest {
protected:
    using Flow = TFlow<Book>;

    void seed() override { inData([] { for (int i = 1; i <= 5; i++) book("L" + std::to_string(i)).save(); }); }

    static Textes titles(const Tlist<Book>& all) { return of(all, [](auto& b) { return b.title.get(); }); }
    /** Charge un lot, et attend qu'il soit fini. */
    static Textes page(Flow& flow, Flow::Ask filter = nullptr, Flow::Ask order = nullptr) {
        const auto got = std::make_shared<std::promise<Tlist<Book>>>();
        auto later = got->get_future();
        flow.load(std::move(filter), std::move(order), [got](const Tlist<Book>& all) { got->set_value(all); });
        if (later.wait_for(std::chrono::seconds(10)) != std::future_status::ready) { ADD_FAILURE() << "le lot n'est pas arrivé"; return {}; }
        EXPECT_TRUE(awaitUntil([&] { return !flow.isLoading.value(); }));
        return titles(later.get());
    }
};

TEST_F(TFlowTest, manualChargeUnLotParAppel) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 2);
    EXPECT_EQ(page(flow), (Textes{ "L1", "L2" }));
    EXPECT_EQ(flow.all.value().size(), 2u);
    EXPECT_EQ(page(flow), (Textes{ "L3", "L4" }));
    EXPECT_EQ(flow.all.value().size(), 4u);
    EXPECT_EQ(page(flow), (Textes{ "L5" }));
    EXPECT_EQ(flow.all.value().size(), 5u);
}

TEST_F(TFlowTest, manualUnLotAuDelaDeLaFinEstVide) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 5);
    EXPECT_EQ(page(flow).size(), 5u);
    EXPECT_EQ(page(flow), Textes{});
    EXPECT_EQ(flow.all.value().size(), 5u);
}

TEST_F(TFlowTest, autoChargeToutPuisLeDit) {
    Flow flow(Book::tms, Flow::Mode::AUTO, 2);
    EXPECT_FALSE(flow.isComplete.value());
    flow.load();
    EXPECT_TRUE(awaitUntil([&] { return flow.isComplete.value() && !flow.isLoading.value(); }));
    EXPECT_EQ(titles(flow.all), (Textes{ "L1", "L2", "L3", "L4", "L5" }));
}

TEST_F(TFlowTest, resetVideEtRecommence) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 2);
    page(flow);
    flow.reset();
    EXPECT_EQ(flow.all.value().size(), 0u);
    EXPECT_EQ(page(flow), (Textes{ "L1", "L2" }));
}

TEST_F(TFlowTest, unFiltreEtUnOrdre) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 10);
    EXPECT_EQ(page(flow, [](Book& b) { return b.title.like("L%"); }, [](Book& b) { return -b._id; }), (Textes{ "L5", "L4", "L3", "L2", "L1" }));
}

TEST_F(TFlowTest, uneRequeteEntiere) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 2);
    const auto got = std::make_shared<std::promise<Textes>>();
    flow.fetch([](const Tms<Book>& tms, Book& b) { return tms.filter(b.title != "L1").order(-b.title); }, [got](const Tlist<Book>& all) { got->set_value(titles(all)); });
    EXPECT_EQ(got->get_future().get(), (Textes{ "L5", "L4" }));
}

TEST_F(TFlowTest, unSeulChargementALaFois) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 1);
    std::atomic<int> loaded{ 0 };
    TGate::dataAwait(Book::tms, [&] {                       // la base est prise : le premier chargement attend
        for (int i = 0; i < 5; i++) flow.load([&](const Tlist<Book>&) { loaded++; });
    });
    EXPECT_TRUE(awaitUntil([&] { return !flow.isLoading.value(); }));
    EXPECT_EQ(loaded, 1);
    EXPECT_EQ(flow.all.value().size(), 1u);
}

TEST_F(TFlowTest, ajouterEtAnnoncerUnChangement) {
    Flow flow(Book::tms, Flow::Mode::MANUAL, 2);
    page(flow, nullptr, [](Book& b) { return -b._id; });    // le plus récent en tête
    EXPECT_EQ(titles(flow.all), (Textes{ "L5", "L4" }));
    Book neuf = book("L6");
    inData([&] { neuf.save(); });
    flow.add({ neuf });
    flow.add({ neuf });
    EXPECT_EQ(titles(flow.all), (Textes{ "L6", "L5", "L4" }));
    Book l4 = flow.all.value()[2];
    l4.title = "L4 bis";
    flow.notify({ l4 });
    EXPECT_TRUE(awaitUntil([&] { return titles(flow.all) == Textes{ "L4 bis", "L6", "L5" }; }));
    flow.order(Top::Asc);
    EXPECT_TRUE(awaitUntil([&] { return titles(flow.all) == Textes{ "L4 bis", "L5", "L6" }; }));
}

TEST_F(TFlowTest, unChargementFinitMemeSiLeFluxNexistePlus) {
    std::promise<int> got;
    TGate::dataAwait(Book::tms, [&] { Flow(Book::tms, Flow::Mode::MANUAL, 3).load([&](const Tlist<Book>& all) { got.set_value(static_cast<int>(all.size())); }); });
    EXPECT_EQ(got.get_future().get(), 3);
}
