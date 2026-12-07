#include <gtest/gtest.h>
#include "campus/delivery.h"
#include "campus/delivery_session.h"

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
        ASSERT_EQ(plan.route.get_size(), 3);
        EXPECT_EQ(plan.route.get(0), campus::DispatchA);
        EXPECT_EQ(plan.route.get(1), campus::Passage);
        EXPECT_EQ(plan.route.get(2), campus::BuildingB);
    }
}

TEST(CampusDelivery, ClosingThePassageChangesTheDispatchAndDeadlineResult)
{
    campus::CampusMap map;
    ASSERT_TRUE(map.close_passage(2));
    EXPECT_FALSE(map.close_passage(2));
    EXPECT_FALSE(map.graph().has_edge(campus::Passage, campus::BuildingB));

    for (auto method : {DijkstraMethod::Scan, DijkstraMethod::Heap})
    {
        const auto plan = map.plan_delivery(campus::BuildingB, method);
        ASSERT_TRUE(plan.has_route());
        EXPECT_EQ(plan.dispatch, campus::DispatchB);
        EXPECT_EQ(plan.minutes, 10);
        EXPECT_FALSE(plan.meets_deadline(8));
        ASSERT_EQ(plan.route.get_size(), 3);
        EXPECT_EQ(plan.route.get(0), campus::DispatchB);
        EXPECT_EQ(plan.route.get(1), campus::Library);
        EXPECT_EQ(plan.route.get(2), campus::BuildingB);
    }
}

TEST(CampusDelivery, ClosingAllWaysIntoDestinationMakesItUnreachableAndResetRestoresThem)
{
    campus::CampusMap map;
    ASSERT_TRUE(map.close_passage(2));
    ASSERT_TRUE(map.close_passage(4));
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

    EXPECT_EQ(map.plan_delivery(campus::Workshop, DijkstraMethod::Scan).minutes, 8);
    ASSERT_TRUE(map.close_passage(5));
    EXPECT_FALSE(map.graph().has_edge(campus::Library, campus::Workshop));
    EXPECT_TRUE(map.graph().has_edge(campus::Workshop, campus::Library));
    const auto plan = map.plan_delivery(campus::Workshop, DijkstraMethod::Heap);
    EXPECT_EQ(plan.dispatch, campus::DispatchA);
    EXPECT_EQ(plan.minutes, 11);
}

TEST(CampusDeliverySession, TogglesPassagesAndRecalculatesWithoutChangingTheirIds)
{
    campus::DeliverySession session;
    EXPECT_EQ(session.plan().minutes, 7);
    EXPECT_TRUE(session.is_on_route(1));
    const auto passage_id = session.passages().get(1).id;

    session.toggle_passage(1);
    EXPECT_TRUE(session.is_closed(1));
    EXPECT_FALSE(session.is_on_route(1));
    EXPECT_EQ(session.plan().dispatch, campus::DispatchB);
    EXPECT_EQ(session.plan().minutes, 10);
    EXPECT_FALSE(session.plan().meets_deadline(session.deadline()));

    session.toggle_passage(3);
    EXPECT_FALSE(session.plan().has_route());
    session.toggle_passage(1);
    EXPECT_FALSE(session.is_closed(1));
    EXPECT_EQ(session.passages().get(1).id, passage_id);
    EXPECT_TRUE(session.is_on_route(1));
    EXPECT_EQ(session.plan().minutes, 7);
}

TEST(CampusDeliverySession, KeepsSelectionAndDeadlineWhenResettingPassages)
{
    campus::DeliverySession session;
    EXPECT_FALSE(session.choose_destination(campus::Library));
    EXPECT_EQ(session.destination(), campus::BuildingB);
    EXPECT_EQ(session.plan().minutes, 7);
    ASSERT_TRUE(session.choose_destination(campus::Workshop));
    session.choose_method(DijkstraMethod::Scan);
    session.change_deadline(-2);
    session.toggle_passage(4);
    EXPECT_EQ(session.plan().minutes, 11);

    session.reset_passages();
    EXPECT_EQ(session.destination(), campus::Workshop);
    EXPECT_EQ(session.method(), DijkstraMethod::Scan);
    EXPECT_EQ(session.deadline(), 6);
    EXPECT_EQ(session.plan().minutes, 8);
    EXPECT_FALSE(session.is_closed(4));
}
