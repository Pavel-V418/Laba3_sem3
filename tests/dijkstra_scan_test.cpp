#include <limits>
#include <gtest/gtest.h>
#include "algorithms/dijkstra_scan.h"

TEST(DijkstraScan, ImprovesAnExistingPathAndRestoresRoute) {
    Graph<int> graph(4, GraphKind::Directed);
    graph.add_edge(0, 1, 4);
    graph.add_edge(0, 2, 1);
    graph.add_edge(2, 1, 2);
    const auto paths = dijkstra_scan(graph, 0);

    EXPECT_EQ(paths.distance(1).value, 3);
    const auto route = paths.path_to(1);
    ASSERT_EQ(route.status, PathStatus::Finite);
    ASSERT_EQ(route.value.get_size(), 3);
    EXPECT_EQ(route.value.get(0), 0);
    EXPECT_EQ(route.value.get(1), 2);
    EXPECT_EQ(route.value.get(2), 1);
    EXPECT_EQ(paths.status(3), PathStatus::Unreachable);
    EXPECT_EQ(paths.path_to(3).status, PathStatus::Unreachable);
    EXPECT_EQ(paths.distance(3).status, PathStatus::Unreachable);
    ASSERT_EQ(paths.distance(0).status, PathStatus::Finite);
    EXPECT_EQ(paths.distance(0).value, 0);
    const auto origin = paths.path_to(0);
    ASSERT_EQ(origin.status, PathStatus::Finite);
    ASSERT_EQ(origin.value.get_size(), 1);
    EXPECT_EQ(origin.value.get(0), 0);
}

TEST(DijkstraScan, HandlesUndirectedFractionalEdgesAndZeroCycle) {
    Graph<double> graph(4, GraphKind::Undirected);
    graph.add_edge(1, 0, 0);
    graph.add_edge(1, 2, 1.25);
    graph.add_edge(2, 3, 0.5);
    const auto paths = dijkstra_scan(graph, 0);
    EXPECT_DOUBLE_EQ(paths.distance(1).value, 0);
    EXPECT_DOUBLE_EQ(paths.distance(3).value, 1.75);
    EXPECT_EQ(paths.path_to(3).value.get_size(), 4);
}

TEST(DijkstraScan, DistinguishesMaximumDistanceOverflowAndUnreachable) {
    Graph<int> graph(8, GraphKind::Directed);
    const int max = std::numeric_limits<int>::max();
    ASSERT_TRUE(graph.remove_vertex(4));
    graph.add_edge(0, 1, max);
    graph.add_edge(1, 2, 1);
    graph.add_edge(2, 3, 0);
    graph.add_edge(1, 5, 1);
    graph.add_edge(1, 6, 0);
    graph.add_edge(6, 5, 0);
    const auto paths = dijkstra_scan(graph, 0);
    EXPECT_EQ(paths.distance(1).value, max);
    EXPECT_EQ(paths.status(2), PathStatus::Overflow);
    EXPECT_EQ(paths.status(3), PathStatus::Overflow);
    EXPECT_EQ(paths.path_to(3).status, PathStatus::Overflow);
    EXPECT_EQ(paths.distance(3).status, PathStatus::Overflow);
    EXPECT_EQ(paths.distance(5).value, max);
    EXPECT_EQ(paths.status(7), PathStatus::Unreachable);
}

TEST(DijkstraScan, RejectsInvalidSource) {
    Graph<int> graph(1, GraphKind::Directed);
    EXPECT_EQ(dijkstra_scan(graph, -1).status(0), PathStatus::UnknownSource);
    EXPECT_EQ(dijkstra_scan(graph, 1).status(0), PathStatus::UnknownSource);
    Graph<int> empty(0, GraphKind::Directed);
    EXPECT_EQ(dijkstra_scan(empty, 0).status(0), PathStatus::UnknownSource);
}
