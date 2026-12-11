#include <gtest/gtest.h>
#include "campus/delivery.hpp"
#include "campus/delivery_session.hpp"

namespace {

// Номера рёбер демо-карты (см. make_demo_graph): ID выдаются по порядку добавления, с 1
constexpr int passage_to_building = 2;   // Центр. проход -> Корпус Б
constexpr int parking_to_workshop = 4;   // Парковка -> Мастерская (обратное направление — #5)
constexpr int square_to_building = 11;   // Площадь -> Корпус Б

void ExpectRoute(const campus::DeliveryPlan& plan, std::initializer_list<int> expected)
{
    ASSERT_EQ(plan.route.get_size(), static_cast<int>(expected.size()));
    int index = 0;
    for (int vertex : expected)
        EXPECT_EQ(plan.route.get(index++), vertex);
}

} // Безымянное пространство имён

TEST(CampusDelivery, BothAlgorithmsFindTheFastestDispatchAndRestoreForwardRoute)
{
    const campus::CampusMap map;
    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap})
    {
        const auto plan = map.plan_delivery(campus::BuildingB, method);
        ASSERT_TRUE(plan.has_route());
        EXPECT_EQ(plan.dispatch, campus::DispatchA);
        EXPECT_EQ(plan.minutes, 7);
        EXPECT_TRUE(plan.meets_deadline(8));
        EXPECT_TRUE(plan.meets_deadline(7));
        EXPECT_FALSE(plan.meets_deadline(6));
        ExpectRoute(plan, {campus::DispatchA, campus::Passage, campus::BuildingB});
    }
}

TEST(CampusDelivery, EachDestinationIsServedByItsNearestDispatch)
{
    const campus::CampusMap map;
    struct Expected { int destination; int dispatch; int minutes; };
    const Expected cases[] = {
        {campus::BuildingB, campus::DispatchA, 7},
        {campus::Workshop, campus::DispatchA, 5},
        {campus::Canteen, campus::DispatchC, 6},
        {campus::Dormitory, campus::DispatchC, 6},
        {campus::SportsHall, campus::DispatchB, 7}
    };
    for (const auto& expected : cases)
    {
        for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap})
        {
            const auto plan = map.plan_delivery(expected.destination, method);
            ASSERT_TRUE(plan.has_route());
            EXPECT_EQ(plan.dispatch, expected.dispatch);
            EXPECT_EQ(plan.minutes, expected.minutes);
            EXPECT_EQ(plan.route.get(0), expected.dispatch);
            EXPECT_EQ(plan.route.get(plan.route.get_size() - 1), expected.destination);
        }
    }
}

TEST(CampusDelivery, ClosingThePassageChangesTheDispatchAndDeadlineResult)
{
    campus::CampusMap map;
    ASSERT_TRUE(map.close_passage(passage_to_building));
    EXPECT_FALSE(map.close_passage(passage_to_building));
    EXPECT_FALSE(map.graph().has_edge(campus::Passage, campus::BuildingB));

    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap})
    {
        const auto plan = map.plan_delivery(campus::BuildingB, method);
        ASSERT_TRUE(plan.has_route());
        EXPECT_EQ(plan.dispatch, campus::DispatchB);
        EXPECT_EQ(plan.minutes, 11);
        EXPECT_FALSE(plan.meets_deadline(8));
        ExpectRoute(plan, {campus::DispatchB, campus::Bridge, campus::Square, campus::BuildingB});
    }
}

TEST(CampusDelivery, ClosingAllWaysIntoDestinationMakesItUnreachableAndResetRestoresThem)
{
    campus::CampusMap map;
    ASSERT_TRUE(map.close_passage(passage_to_building));
    ASSERT_TRUE(map.close_passage(square_to_building));
    const auto plan = map.plan_delivery(campus::BuildingB, DijkstraMethod::Heap);
    EXPECT_EQ(plan.status, campus::DeliveryStatus::NoRoute);
    EXPECT_FALSE(plan.has_route());
    EXPECT_FALSE(plan.meets_deadline(20));
    EXPECT_EQ(plan.route.get_size(), 0);

    map.reset();
    EXPECT_EQ(map.plan_delivery(campus::BuildingB, DijkstraMethod::Heap).minutes, 7);
}

TEST(CampusDelivery, ValidatesDestinationAndKeepsOppositeDirectionOpen)
{
    campus::CampusMap map;
    EXPECT_EQ(map.plan_delivery(-1, DijkstraMethod::Scan).status, campus::DeliveryStatus::InvalidDestination);
    EXPECT_EQ(map.plan_delivery(campus::Library, DijkstraMethod::Scan).status, campus::DeliveryStatus::InvalidDestination);
    EXPECT_EQ(map.plan_delivery(campus::DispatchA, DijkstraMethod::Scan).status, campus::DeliveryStatus::InvalidDestination);

    EXPECT_EQ(map.plan_delivery(campus::Workshop, DijkstraMethod::Scan).minutes, 5);
    ASSERT_TRUE(map.close_passage(parking_to_workshop));
    EXPECT_FALSE(map.graph().has_edge(campus::Parking, campus::Workshop));
    EXPECT_TRUE(map.graph().has_edge(campus::Workshop, campus::Parking));
    const auto plan = map.plan_delivery(campus::Workshop, DijkstraMethod::Heap);
    EXPECT_EQ(plan.dispatch, campus::DispatchB);
    EXPECT_EQ(plan.minutes, 8);
    ExpectRoute(plan, {campus::DispatchB, campus::Library, campus::Workshop});
}

TEST(CampusDeliverySession, TogglesPassagesAndRecalculatesWithoutChangingTheirIds)
{
    const int passage = passage_to_building - 1;  // индекс в массиве проходов
    const int square = square_to_building - 1;
    campus::DeliverySession session;
    EXPECT_EQ(session.plan().minutes, 7);
    EXPECT_TRUE(session.is_on_route(passage));
    const auto passage_id = session.passages().get(passage).id;

    session.toggle_passage(passage);
    EXPECT_TRUE(session.is_closed(passage));
    EXPECT_FALSE(session.is_on_route(passage));
    EXPECT_TRUE(session.is_on_route(square));
    EXPECT_EQ(session.plan().dispatch, campus::DispatchB);
    EXPECT_EQ(session.plan().minutes, 11);
    EXPECT_FALSE(session.plan().meets_deadline(session.deadline()));

    session.toggle_passage(square);
    EXPECT_FALSE(session.plan().has_route());
    session.toggle_passage(passage);
    EXPECT_FALSE(session.is_closed(passage));
    EXPECT_EQ(session.passages().get(passage).id, passage_id);
    EXPECT_TRUE(session.is_on_route(passage));
    EXPECT_EQ(session.plan().minutes, 7);
}

TEST(CampusDeliverySession, KeepsSelectionAndDeadlineWhenResettingPassages)
{
    const int parking = parking_to_workshop - 1;
    campus::DeliverySession session;
    EXPECT_FALSE(session.choose_destination(campus::Library));
    EXPECT_EQ(session.destination(), campus::BuildingB);
    EXPECT_EQ(session.plan().minutes, 7);
    ASSERT_TRUE(session.choose_destination(campus::Workshop));
    session.choose_method(DijkstraMethod::Scan);
    session.change_deadline(-2);
    session.toggle_passage(parking);
    EXPECT_EQ(session.plan().minutes, 8);

    session.reset_passages();
    EXPECT_EQ(session.destination(), campus::Workshop);
    EXPECT_EQ(session.method(), DijkstraMethod::Scan);
    EXPECT_EQ(session.deadline(), 6);
    EXPECT_EQ(session.plan().minutes, 5);
    EXPECT_FALSE(session.is_closed(parking));
}

TEST(CampusDelivery, PlansRouteBetweenAnyTwoPlaces)
{
    const campus::CampusMap map;
    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap})
    {
        // Из Парковки в Столовую: Парковка -> Мастерская -> Библиотека -> Площадь -> Столовая = 3 + 3 + 4 + 4
        const auto plan = map.plan_route(campus::Parking, campus::Canteen, method);
        ASSERT_TRUE(plan.has_route());
        EXPECT_EQ(plan.dispatch, campus::Parking);
        EXPECT_EQ(plan.minutes, 14);
        ExpectRoute(plan, {campus::Parking, campus::Workshop, campus::Library, campus::Square, campus::Canteen});
    }

    // Из места в него же — путь из одной вершины за 0 минут
    const auto same = map.plan_route(campus::Square, campus::Square, DijkstraMethod::Heap);
    EXPECT_EQ(same.minutes, 0);
    ExpectRoute(same, {campus::Square});

    // Проходы односторонние: из Корпуса Б в Пункт А не попасть
    EXPECT_EQ(map.plan_route(campus::BuildingB, campus::DispatchA, DijkstraMethod::Scan).status,
              campus::DeliveryStatus::NoRoute);
    EXPECT_EQ(map.plan_route(-1, campus::Square, DijkstraMethod::Scan).status,
              campus::DeliveryStatus::InvalidDestination);
}

TEST(CampusDeliverySession, TwoClicksOnTheMapChooseWhereFromAndWhereTo)
{
    campus::DeliverySession session;
    EXPECT_EQ(session.source(), campus::DeliverySession::nearest_dispatch);
    EXPECT_TRUE(session.choosing_source());

    ASSERT_TRUE(session.choose_place(campus::Parking));   // первый клик — откуда
    EXPECT_EQ(session.source(), campus::Parking);
    EXPECT_FALSE(session.choosing_source());
    ASSERT_TRUE(session.choose_place(campus::Canteen));   // второй клик — куда
    EXPECT_EQ(session.destination(), campus::Canteen);
    EXPECT_TRUE(session.choosing_source());
    EXPECT_EQ(session.plan().dispatch, campus::Parking);
    EXPECT_EQ(session.plan().minutes, 14);

    // Можно перевыбрать только «куда»
    session.pick_destination();
    ASSERT_TRUE(session.choose_place(campus::Library));
    EXPECT_EQ(session.source(), campus::Parking);
    EXPECT_EQ(session.plan().minutes, 6);
    EXPECT_FALSE(session.choose_place(campus::PlaceCount));

    // «Авто»: ближайший пункт ищется только для корпусов
    session.use_nearest_dispatch();
    EXPECT_EQ(session.plan().status, campus::DeliveryStatus::InvalidDestination);
    EXPECT_FALSE(session.choosing_source());
    ASSERT_TRUE(session.choose_place(campus::SportsHall));
    EXPECT_EQ(session.plan().dispatch, campus::DispatchB);
    EXPECT_EQ(session.plan().minutes, 7);
}
