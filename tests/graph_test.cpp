#include <limits>
#include <string>
#include <gtest/gtest.h>
#include "algorithms/dijkstra.hpp"
#include "graph/graph.hpp"

TEST(Graph, DirectedEdgesHaveOneDirectionAndCanHaveZeroWeight) {
    DirectedGraph<int> graph(3);
    const EdgeId edge = graph.add_edge(0, 1, 0).id;
    EXPECT_EQ(graph.vertex_count(), 3);
    EXPECT_EQ(graph.edge_count(), 1);
    ASSERT_EQ(graph.vertex(0).get_value().incident_edges.get_length(), 1);
    ASSERT_EQ(graph.vertex(1).get_value().incident_edges.get_length(), 1);
    EXPECT_EQ(graph.vertex(0).get_value().incident_edges.get(0), edge);
    EXPECT_EQ(graph.vertex(1).get_value().incident_edges.get(0), edge);
    EXPECT_TRUE(graph.vertex(2).get_value().incident_edges.is_empty());
    ASSERT_EQ(graph.outgoing(0).get_value().get_length(), 1);
    EXPECT_EQ(graph.outgoing(0).get_value().get(0).from, 0);
    EXPECT_EQ(graph.outgoing(0).get_value().get(0).to, 1);
    EXPECT_EQ(graph.outgoing(0).get_value().get(0).weight, 0);
    EXPECT_TRUE(graph.outgoing(1).get_value().is_empty());
    EXPECT_TRUE(graph.outgoing(2).get_value().is_empty());
}

TEST(Graph, UndirectedEdgesAreSymmetricAndCountedOnce) {
    UndirectedGraph<double> graph(2);
    const EdgeId id = graph.add_edge(0, 1, 2.5).id;
    const auto forward = graph.outgoing(0).get_value();
    const auto reverse = graph.outgoing(1).get_value();
    ASSERT_EQ(forward.get_length(), 1);
    ASSERT_EQ(reverse.get_length(), 1);
    EXPECT_EQ(forward.get(0).id, id);
    EXPECT_EQ(forward.get(0).from, 0);
    EXPECT_EQ(forward.get(0).to, 1);
    EXPECT_EQ(reverse.get(0).id, id);
    EXPECT_EQ(reverse.get(0).from, 1);
    EXPECT_EQ(reverse.get(0).to, 0);
    EXPECT_DOUBLE_EQ(reverse.get(0).weight, 2.5);
    EXPECT_EQ(graph.edge_count(), 1);
    EXPECT_EQ(graph.edge(id).get_value().from, 0);
    EXPECT_EQ(graph.edge(id).get_value().to, 1);
}

TEST(Graph, KeepsParallelEdgesAndStoresLoopOnce) {
    UndirectedGraph<int> graph(2);
    graph.add_edge(0, 1, 3);
    graph.add_edge(0, 1, 5);
    graph.add_edge(0, 0, 7);
    ASSERT_EQ(graph.outgoing(0).get_value().get_length(), 3);
    EXPECT_EQ(graph.outgoing(0).get_value().get(1).weight, 5);
    EXPECT_EQ(graph.outgoing(0).get_value().get(2).to, 0);
    EXPECT_EQ(graph.outgoing(1).get_value().get_length(), 2);
    EXPECT_EQ(graph.edge_count(), 3);
}

TEST(Graph, ChecksVerticesAndWeightsBeforeMutation) {
    UndirectedGraph<double> graph(2);
    EXPECT_EQ(graph.add_edge(0, 2, 1).status, EdgeEditStatus::VertexNotFound);
    EXPECT_EQ(graph.add_edge(-1, 0, 1).status, EdgeEditStatus::VertexNotFound);
    EXPECT_EQ(graph.add_edge(0, 1, -1).status, EdgeEditStatus::InvalidWeight);
    EXPECT_EQ(graph.add_edge(0, 1, std::numeric_limits<double>::infinity()).status, EdgeEditStatus::InvalidWeight);
    EXPECT_EQ(graph.add_edge(0, 1, std::numeric_limits<double>::quiet_NaN()).status, EdgeEditStatus::InvalidWeight);
    EXPECT_EQ(graph.edge_count(), 0);
    EXPECT_TRUE(graph.outgoing(0).get_value().is_empty());
    EXPECT_TRUE(graph.outgoing(1).get_value().is_empty());
}

TEST(Graph, ReportsFailedEditsWithoutChangingIdsOrIncidentEdges) {
    UndirectedGraph<double> graph(3);
    ASSERT_TRUE(graph.remove_vertex(1));
    EXPECT_FALSE(graph.vertex_index(1).has_value());
    ASSERT_TRUE(graph.vertex_index(0).has_value());
    EXPECT_EQ(graph.vertex_index(0).get_value(), 0);
    EXPECT_EQ(graph.vertex_index(2).get_value(), 1);
    EXPECT_EQ(graph.add_edge(1, 0, 1).status, EdgeEditStatus::VertexNotFound);
    EXPECT_EQ(graph.add_edge(0, 1, 1).status, EdgeEditStatus::VertexNotFound);
    for (double weight : {-1.0, std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity()}) {
        EXPECT_EQ(graph.add_edge(0, 2, weight).status, EdgeEditStatus::InvalidWeight);
    }
    EXPECT_EQ(graph.edge_count(), 0);
    EXPECT_TRUE(graph.outgoing(0).get_value().is_empty());
    EXPECT_TRUE(graph.outgoing(2).get_value().is_empty());
    const auto added = graph.add_edge(0, 2, 0);
    ASSERT_EQ(added.status, EdgeEditStatus::Success);
    const auto id = added.id;
    EXPECT_EQ(id, 1);
    ASSERT_EQ(graph.set_edge_weight(id, 3.5), EdgeEditStatus::Success);
    const auto found = graph.edge(id);
    ASSERT_TRUE(found.has_value());
    EXPECT_DOUBLE_EQ(found.get_value().weight, 3.5);
    ASSERT_TRUE(graph.remove_edge(id));
    EXPECT_FALSE(graph.edge(id).has_value());
}

TEST(Graph, AllowsEmptyGraphAndRejectsNegativeSize) {
    DirectedGraph<int> graph(0);
    EXPECT_EQ(graph.vertex_count(), 0);
    EXPECT_EQ(graph.edge_count(), 0);
    EXPECT_FALSE(graph.outgoing(0).has_value());
    EXPECT_THROW((DirectedGraph<int>{-1}), std::invalid_argument);
}

TEST(Graph, EditsEqualParallelEdgesIndividuallyInAnUndirectedGraph) {
    UndirectedGraph<double> graph(2);
    const int first = graph.add_edge(0, 1, 2.5).id;
    const int second = graph.add_edge(1, 0, 2.5).id;
    const int loop = graph.add_edge(1, 1, 4).id;
    EXPECT_NE(first, second);

    graph.set_edge_weight(second, 0.5);
    const auto forward = graph.edges_between(0, 1).get_value();
    const auto reverse = graph.edges_between(1, 0).get_value();
    ASSERT_EQ(forward.get_length(), 2);
    ASSERT_EQ(reverse.get_length(), 2);
    EXPECT_EQ(forward.get(0).id, first);
    EXPECT_EQ(forward.get(1).id, second);
    EXPECT_EQ(reverse.get(1).id, second);
    EXPECT_EQ(reverse.get(1).from, 1);
    EXPECT_EQ(reverse.get(1).to, 0);
    EXPECT_DOUBLE_EQ(forward.get(0).weight, 2.5);
    EXPECT_DOUBLE_EQ(forward.get(1).weight, 0.5);
    EXPECT_DOUBLE_EQ(reverse.get(1).weight, 0.5);
    EXPECT_DOUBLE_EQ(graph.edge(second).get_value().weight, 0.5);
    EXPECT_EQ(graph.degree(0).get_value(), 2);
    EXPECT_EQ(graph.degree(1).get_value(), 4);

    EXPECT_TRUE(graph.remove_edge(first));
    EXPECT_FALSE(graph.remove_edge(first));
    EXPECT_FALSE(graph.edge(first).has_value());
    ASSERT_EQ(graph.vertex(0).get_value().incident_edges.get_length(), 1);
    ASSERT_EQ(graph.vertex(1).get_value().incident_edges.get_length(), 2);
    EXPECT_EQ(graph.vertex(0).get_value().incident_edges.get(0), second);
    EXPECT_EQ(graph.vertex(1).get_value().incident_edges.get(0), second);
    EXPECT_EQ(graph.vertex(1).get_value().incident_edges.get(1), loop);
    ASSERT_EQ(graph.outgoing(0).get_value().get_length(), 1);
    ASSERT_EQ(graph.outgoing(1).get_value().get_length(), 2);
    EXPECT_EQ(graph.outgoing(0).get_value().get(0).id, second);
    EXPECT_EQ(graph.outgoing(1).get_value().get(0).id, second);
    EXPECT_EQ(graph.degree(1).get_value(), 3);

    EXPECT_TRUE(graph.remove_edge(loop));
    EXPECT_EQ(graph.vertex(1).get_value().incident_edges.get_length(), 1);
    EXPECT_EQ(graph.degree(1).get_value(), 1);
    EXPECT_EQ(graph.edge_count(), 1);
}

TEST(Graph, InspectsEdgesAndDegreesInADirectedGraph) {
    DirectedGraph<int> graph(4);
    const auto forward = graph.add_edge(0, 2, 3).id;
    const auto loop = graph.add_edge(2, 2, 1).id;
    const auto other = graph.add_edge(3, 2, 5).id;

    EXPECT_TRUE(graph.has_edge(0, 2));
    EXPECT_FALSE(graph.has_edge(2, 0));
    EXPECT_TRUE(graph.edges_between(2, 0).get_value().is_empty());
    EXPECT_EQ(graph.in_degree(2).get_value(), 3);
    EXPECT_EQ(graph.out_degree(2).get_value(), 1);
    EXPECT_EQ(graph.in_degree(1).get_value(), 0);
    EXPECT_EQ(graph.out_degree(1).get_value(), 0);
    const auto incoming = graph.incoming(2).get_value();
    ASSERT_EQ(incoming.get_length(), 3);
    EXPECT_EQ(incoming.get(0).id, forward);
    EXPECT_EQ(incoming.get(0).from, 0);
    EXPECT_EQ(incoming.get(0).to, 2);
    EXPECT_EQ(incoming.get(1).id, loop);
    EXPECT_EQ(incoming.get(2).id, other);
    ASSERT_EQ(graph.vertex(2).get_value().incident_edges.get_length(), 3);
    EXPECT_EQ(graph.vertex(2).get_value().incident_edges.get(1), loop);

    graph.set_edge_weight(other, 7);
    EXPECT_EQ(graph.outgoing(3).get_value().get(0).weight, 7);
    EXPECT_TRUE(graph.remove_edge(forward));
    ASSERT_EQ(graph.edges().get_size(), 2);
    EXPECT_EQ(graph.edges().get(0).id, loop);
    EXPECT_EQ(graph.edges().get(1).id, other);
    EXPECT_EQ(graph.in_degree(2).get_value(), 2);
    EXPECT_TRUE(graph.vertex(0).get_value().incident_edges.is_empty());
    ASSERT_EQ(graph.vertex(2).get_value().incident_edges.get_length(), 2);
    EXPECT_EQ(graph.vertex(2).get_value().incident_edges.get(0), loop);
    EXPECT_EQ(graph.vertex(2).get_value().incident_edges.get(1), other);
}

TEST(Graph, ListsUndirectedEdgesOnceAndOrientsIncomingTowardTheVertex) {
    UndirectedGraph<int> graph(2);
    const auto edge = graph.add_edge(0, 1, 4).id;
    const auto loop = graph.add_edge(0, 0, 5).id;
    ASSERT_EQ(graph.edges().get_size(), 2);
    EXPECT_EQ(graph.edges().get(0).id, edge);
    const auto incoming = graph.incoming(0).get_value();
    ASSERT_EQ(incoming.get_length(), 2);
    EXPECT_EQ(incoming.get(0).id, edge);
    EXPECT_EQ(incoming.get(0).from, 1);
    EXPECT_EQ(incoming.get(0).to, 0);
    EXPECT_EQ(incoming.get(1).id, loop);
}

TEST(Graph, RemovesIncidentEdgesAndPreservesVertexIdsAndDataInBothModes) {
    const auto check = [](auto graph) {
        const auto kind = graph.kind();
        EXPECT_EQ(graph.add_vertex("library"), 2);
        EXPECT_EQ(graph.add_vertex("workshop"), 3);
        const auto incoming = graph.add_edge(0, 1, 3).id;
        const auto outgoing = graph.add_edge(1, 2, 4).id;
        const auto loop = graph.add_edge(1, 1, 5).id;
        const auto survivor = graph.add_edge(2, 3, 7).id;

        EXPECT_TRUE(graph.remove_vertex(1));
        EXPECT_EQ(graph.vertex_count(), 3);
        EXPECT_FALSE(graph.has_vertex(1));
        EXPECT_TRUE(graph.has_vertex(3));
        EXPECT_TRUE(graph.has_vertex(2));
        EXPECT_FALSE(graph.has_vertex(-1));
        EXPECT_FALSE(graph.vertex(1).has_value());
        EXPECT_EQ(graph.vertex_at(1).id, 2);
        EXPECT_EQ(graph.vertex(2).get_value().data, "library");
        EXPECT_EQ(graph.vertex(3).get_value().data, "workshop");
        EXPECT_TRUE(graph.vertex(0).get_value().incident_edges.is_empty());
        ASSERT_EQ(graph.vertex(2).get_value().incident_edges.get_length(), 1);
        ASSERT_EQ(graph.vertex(3).get_value().incident_edges.get_length(), 1);
        EXPECT_EQ(graph.vertex(2).get_value().incident_edges.get(0), survivor);
        EXPECT_EQ(graph.vertex(3).get_value().incident_edges.get(0), survivor);
        EXPECT_EQ(graph.edge_count(), 1);
        EXPECT_FALSE(graph.remove_edge(incoming));
        EXPECT_FALSE(graph.remove_edge(outgoing));
        EXPECT_FALSE(graph.remove_edge(loop));
        EXPECT_EQ(graph.edge(survivor).get_value().from, 2);
        EXPECT_EQ(graph.edge(survivor).get_value().to, 3);
        EXPECT_TRUE(graph.has_edge(2, 3));
        EXPECT_EQ(graph.has_edge(3, 2), kind == GraphKind::Undirected);

        EXPECT_EQ(graph.add_vertex(graph.vertex(2).get_value().data), 4);
        EXPECT_EQ(graph.vertex(4).get_value().data, "library");
        EXPECT_TRUE(graph.outgoing(4).get_value().is_empty());
        EXPECT_GT(graph.add_edge(3, 4, 1).id, survivor);
        graph.set_edge_weight(survivor, 6);
        EXPECT_EQ(graph.outgoing(2).get_value().get(0).weight, 6);
        EXPECT_EQ(dijkstra_scan(graph, 1).status(0), PathStatus::UnknownSource);
        EXPECT_EQ(dijkstra_heap(graph, 1).status(0), PathStatus::UnknownSource);
        for (const auto& paths : {dijkstra_scan(graph, 2), dijkstra_heap(graph, 2)}) {
            EXPECT_EQ(paths.distance(4).value, 7);
            EXPECT_EQ(paths.status(0), PathStatus::Unreachable);
            EXPECT_EQ(paths.status(1), PathStatus::UnknownVertex);
            EXPECT_EQ(paths.distance(1).status, PathStatus::UnknownVertex);
            EXPECT_EQ(paths.path_to(1).status, PathStatus::UnknownVertex);
            const auto route = paths.path_to(4);
            ASSERT_EQ(route.status, PathStatus::Finite);
            ASSERT_EQ(route.value.get_size(), 3);
            EXPECT_EQ(route.value.get(0), 2);
            EXPECT_EQ(route.value.get(1), 3);
            EXPECT_EQ(route.value.get(2), 4);
        }

        EXPECT_TRUE(graph.remove_edge(survivor));
        EXPECT_TRUE(graph.outgoing(2).get_value().is_empty());
        EXPECT_EQ(graph.vertex(3).get_value().data, "workshop");
        EXPECT_EQ(graph.vertex_at(2).id, 3);
        std::decay_t<decltype(graph)> assigned(0);
        assigned = graph;
        EXPECT_TRUE(assigned.set_vertex_data(3, "new workshop"));
        EXPECT_EQ(assigned.vertex(3).get_value().data, "new workshop");
        EXPECT_EQ(graph.vertex(3).get_value().data, "workshop");
        EXPECT_EQ(assigned.add_vertex(), 5);
    };
    check(DirectedGraph<int, std::string>(2));
    check(UndirectedGraph<int, std::string>(2));
}

TEST(Graph, ClearKeepsKindAndDoesNotRecycleIds) {
    DirectedGraph<int> graph(2);
    const auto old_id = graph.add_edge(0, 1, 5).id;
    graph.clear();
    EXPECT_EQ(graph.kind(), GraphKind::Directed);
    EXPECT_EQ(graph.vertex_count(), 0);
    EXPECT_EQ(graph.edge_count(), 0);
    EXPECT_FALSE(graph.remove_edge(old_id));
    EXPECT_EQ(graph.add_vertex(), 2);
    EXPECT_TRUE(graph.outgoing(2).get_value().is_empty());
    EXPECT_GT(graph.add_edge(2, 2, 1).id, old_id);
    EXPECT_TRUE(graph.remove_vertex(2));
    EXPECT_FALSE(graph.remove_vertex(2));
    EXPECT_EQ(graph.vertex_count(), 0);
    EXPECT_EQ(graph.edge_count(), 0);
}

TEST(Graph, RejectsInvalidEditsAndQueriesBeforeChangingEdges) {
    UndirectedGraph<double> graph(2);
    const auto id = graph.add_edge(0, 1, 2.5).id;
    EXPECT_EQ(id, 1);
    EXPECT_FALSE(graph.remove_edge(-1));
    EXPECT_FALSE(graph.remove_edge(0));
    EXPECT_FALSE(graph.edge(-1).has_value());
    EXPECT_EQ(graph.set_edge_weight(0, 1), EdgeEditStatus::EdgeNotFound);
    EXPECT_FALSE(graph.remove_vertex(2));
    EXPECT_FALSE(graph.remove_vertex(-1));
    EXPECT_EQ(graph.set_edge_weight(id + 1, 1), EdgeEditStatus::EdgeNotFound);
    EXPECT_EQ(graph.set_edge_weight(id, -1), EdgeEditStatus::InvalidWeight);
    EXPECT_EQ(graph.set_edge_weight(id, std::numeric_limits<double>::quiet_NaN()), EdgeEditStatus::InvalidWeight);
    EXPECT_FALSE(graph.has_edge(0, 2));
    EXPECT_FALSE(graph.has_edge(-1, 0));
    EXPECT_FALSE(graph.edges_between(0, -1).has_value());
    EXPECT_FALSE(graph.incoming(2).has_value());
    EXPECT_EQ(graph.vertex_count(), 2);
    EXPECT_EQ(graph.edge_count(), 1);
    EXPECT_DOUBLE_EQ(graph.edge(id).get_value().weight, 2.5);
    EXPECT_DOUBLE_EQ(graph.outgoing(0).get_value().get(0).weight, 2.5);
    EXPECT_DOUBLE_EQ(graph.outgoing(1).get_value().get(0).weight, 2.5);
}

TEST(Graph, CopiesKeepTheirOwnEdgesAndAdjacency) {
    UndirectedGraph<int> original(2);
    const auto id = original.add_edge(0, 1, 5).id;
    auto copy = original;
    UndirectedGraph<int> assigned(0);
    assigned = original;
    copy.remove_edge(id);
    assigned.set_edge_weight(id, 4);

    EXPECT_EQ(copy.edge_count(), 0);
    EXPECT_EQ(assigned.kind(), GraphKind::Undirected);
    EXPECT_EQ(assigned.outgoing(1).get_value().get(0).weight, 4);
    EXPECT_EQ(original.edge(id).get_value().weight, 5);
    EXPECT_EQ(original.outgoing(1).get_value().get(0).weight, 5);
}

TEST(Graph, DegreesDistinguishMissingAndIsolatedVertices) {
    DirectedGraph<int> directed(2);
    UndirectedGraph<int> undirected(2);
    ASSERT_TRUE(directed.remove_vertex(0));
    ASSERT_TRUE(undirected.remove_vertex(0));
    EXPECT_FALSE(directed.in_degree(0).has_value());
    EXPECT_FALSE(directed.out_degree(0).has_value());
    EXPECT_FALSE(undirected.degree(0).has_value());
    EXPECT_EQ(directed.in_degree(1).get_value(), 0);
    EXPECT_EQ(directed.out_degree(1).get_value(), 0);
    EXPECT_EQ(undirected.degree(1).get_value(), 0);
    static_assert(!std::is_assignable_v<Graph<int>&, const Graph<int>&>);
    static_assert(!std::is_assignable_v<DirectedGraph<int>&, const UndirectedGraph<int>&>);
}

TEST(Graph, BaseIsAbstractAndKindComesFromType) {
    static_assert(std::is_abstract_v<Graph<int>>);
    DirectedGraph<int> directed(2);
    UndirectedGraph<int> undirected(2);
    const Graph<int>& as_directed = directed;
    const Graph<int>& as_undirected = undirected;
    EXPECT_EQ(as_directed.kind(), GraphKind::Directed);
    EXPECT_EQ(as_undirected.kind(), GraphKind::Undirected);

    // Одинаковый вызов через базу, разное поведение у наследников.
    ASSERT_EQ(directed.add_edge(0, 1, 5).status, EdgeEditStatus::Success);
    ASSERT_EQ(undirected.add_edge(0, 1, 5).status, EdgeEditStatus::Success);
    EXPECT_EQ(as_directed.outgoing(1).get_value().get_length(), 0);
    EXPECT_EQ(as_undirected.outgoing(1).get_value().get_length(), 1);
    EXPECT_EQ(as_undirected.outgoing(1).get_value().get(0).to, 0);
    EXPECT_EQ(as_directed.incoming(0).get_value().get_length(), 0);
    EXPECT_EQ(as_undirected.incoming(0).get_value().get(0).to, 0);
}

TEST(Graph, VerticesGivesReadOnlyAccessInStorageOrder) {
    UndirectedGraph<int> graph(3);
    ASSERT_TRUE(graph.remove_vertex(1));
    const auto& vertices = graph.vertices();
    ASSERT_EQ(vertices.get_size(), graph.vertex_count());
    EXPECT_EQ(vertices.get(0).id, 0);
    EXPECT_EQ(vertices.get(1).id, 2);
    EXPECT_EQ(&vertices.get(1), &graph.vertex_at(1));
}
