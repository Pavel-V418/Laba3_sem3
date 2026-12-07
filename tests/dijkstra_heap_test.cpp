#include <limits>
#include <random>
#include <gtest/gtest.h>
#include "algorithms/dijkstra_heap.h"
#include "algorithms/dijkstra_scan.h"

TEST(DijkstraHeap, ImprovesAQueuedVertexAndRestoresPath) {
    Graph<double> graph(5, GraphKind::Directed);
    graph.add_edge(0, 1, 8);
    graph.add_edge(0, 2, 1.25);
    graph.add_edge(2, 1, 0.5);
    graph.add_edge(1, 3, 0);
    const auto paths = dijkstra_heap(graph, 0);

    EXPECT_DOUBLE_EQ(paths.distance(3).value, 1.75);
    EXPECT_EQ(paths.status(4), PathStatus::Unreachable);
    const auto route = paths.path_to(3);
    ASSERT_EQ(route.status, PathStatus::Finite);
    ASSERT_EQ(route.value.get_size(), 4);
    EXPECT_EQ(route.value.get(0), 0);
    EXPECT_EQ(route.value.get(1), 2);
    EXPECT_EQ(route.value.get(2), 1);
    EXPECT_EQ(route.value.get(3), 3);
}

TEST(DijkstraHeap, HandlesOverflowAndKeepsRepresentableAlternatives) {
    Graph<int> graph(6, GraphKind::Directed);
    const int max = std::numeric_limits<int>::max();
    graph.add_edge(0, 1, max);
    graph.add_edge(1, 2, 1);
    graph.add_edge(2, 3, 0);
    graph.add_edge(1, 4, 1);
    graph.add_edge(1, 5, 0);
    graph.add_edge(5, 4, 0);
    const auto paths = dijkstra_heap(graph, 0);

    EXPECT_EQ(paths.distance(1).value, max);
    EXPECT_EQ(paths.status(2), PathStatus::Overflow);
    EXPECT_EQ(paths.status(3), PathStatus::Overflow);
    EXPECT_EQ(paths.distance(4).value, max);
    EXPECT_EQ(paths.path_to(3).status, PathStatus::Overflow);
    EXPECT_EQ(paths.distance(3).status, PathStatus::Overflow);
}

TEST(DijkstraHeap, RejectsInvalidSource) {
    Graph<int> graph(1, GraphKind::Directed);
    EXPECT_EQ(dijkstra_heap(graph, -1).status(0), PathStatus::UnknownSource);
    EXPECT_EQ(dijkstra_heap(graph, 1).status(0), PathStatus::UnknownSource);
    Graph<int> empty(0, GraphKind::Undirected);
    EXPECT_EQ(dijkstra_heap(empty, 0).status(0), PathStatus::UnknownSource);
}

TEST(DijkstraHeap, MatchesScanOnGeneratedGraphsAndReturnsValidRoutes) {
    std::mt19937 random(17);
    for (auto kind : {GraphKind::Directed, GraphKind::Undirected}) {
        for (int edge_count : {0, 15, 150}) {
            Graph<int> graph(12, kind);
            for (int i = 0; i < edge_count; ++i) {
                const int from = static_cast<int>(random() % graph.vertex_count());
                const int to = static_cast<int>(random() % graph.vertex_count());
                graph.add_edge(from, to, static_cast<int>(random() % 9));
            }

            for (int source = 0; source < graph.vertex_count(); ++source) {
                const auto scan = dijkstra_scan(graph, source);
                const auto heap = dijkstra_heap(graph, source);
                for (int target = 0; target < graph.vertex_count(); ++target) {
                    SCOPED_TRACE(::testing::Message() << "kind=" << static_cast<int>(kind)
                        << " edges=" << edge_count << " source=" << source << " target=" << target);
                    ASSERT_EQ(heap.status(target), scan.status(target));
                    const auto route = heap.path_to(target);
                    ASSERT_EQ(route.status, heap.status(target));
                    if (heap.status(target) == PathStatus::Unreachable) {
                        EXPECT_EQ(route.value.get_size(), 0);
                        continue;
                    }

                    EXPECT_EQ(heap.distance(target).value, scan.distance(target).value);
                    ASSERT_GT(route.value.get_size(), 0);
                    ASSERT_LE(route.value.get_size(), graph.vertex_count());
                    EXPECT_EQ(route.value.get(0), source);
                    EXPECT_EQ(route.value.get(route.value.get_size() - 1), target);

                    int weight = 0;
                    for (int step = 1; step < route.value.get_size(); ++step) {
                        const auto& edges = graph.outgoing(route.value.get(step - 1));
                        int lightest = std::numeric_limits<int>::max();
                        for (int i = 0; i < edges.get_length(); ++i) {
                            const auto& edge = edges.get(i);
                            if (edge.to == route.value.get(step) && edge.weight < lightest)
                                lightest = edge.weight;
                        }
                        ASSERT_NE(lightest, std::numeric_limits<int>::max());
                        weight += lightest;
                    }
                    EXPECT_EQ(weight, heap.distance(target).value);
                }
            }
        }
    }
}
