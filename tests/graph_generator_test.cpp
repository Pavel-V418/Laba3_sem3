#include <limits>

#include <gtest/gtest.h>

#include "algorithms/dijkstra.hpp"
#include "ui/generator/graph_generator.hpp"

TEST(GraphGenerator, RandomGraphsHaveExactlyTheRequestedDistinctEdges)
{
    for (const auto kind : {GraphKind::Directed, GraphKind::Undirected})
    {
        GraphGenerationConfig config;
        config.kind = kind;
        config.vertices = 25;
        config.min_weight = 0.25;
        config.max_weight = 4;
        config.seed = 21;
        const int limit = max_random_edges(config.vertices, config.kind);

        for (const int count : {0, 17, limit - 1, limit})
        {
            config.random_edges = count;
            const auto graph_result = generate_graph(config);
            ASSERT_EQ(graph_result.status, GenerationStatus::Success);
            const auto& graph = graph_result.graph;
            EXPECT_EQ(graph->vertex_count(), config.vertices);
            EXPECT_EQ(graph->edge_count(), count);

            const auto& edges = graph->edges();
            for (int i = 0; i < edges.get_size(); ++i)
            {
                const auto& edge = edges.get(i);
                EXPECT_NE(edge.from, edge.to);
                EXPECT_GE(edge.weight, config.min_weight);
                EXPECT_LE(edge.weight, config.max_weight);
                EXPECT_EQ(graph->edges_between(edge.from, edge.to).get_value().get_length(), 1);
                if (kind == GraphKind::Undirected)
                    EXPECT_EQ(graph->edges_between(edge.to, edge.from).get_value().get_length(), 1);
            }
        }
    }
}

TEST(GraphGenerator, EqualSeedsAndParametersReproduceGraphAndWeights)
{
    GraphGenerationConfig config;
    config.kind = GraphKind::Directed;
    config.vertices = 21;
    config.random_edges = 53;
    config.grid_columns = 5;
    config.min_weight = 1;
    config.max_weight = 8;
    config.seed = 0;

    for (const auto topology : {GraphTopology::Random, GraphTopology::Grid, GraphTopology::Tree})
    {
        config.topology = topology;
        const auto first_result = generate_graph(config);
        ASSERT_EQ(first_result.status, GenerationStatus::Success);
        const auto& first = first_result.graph;
        const auto second_result = generate_graph(config);
        ASSERT_EQ(second_result.status, GenerationStatus::Success);
        const auto& second = second_result.graph;
        ASSERT_GT(first->edge_count(), 0);
        ASSERT_EQ(first->edge_count(), second->edge_count());
        for (int i = 0; i < first->edge_count(); ++i)
        {
            const auto& a = first->edges().get(i);
            const auto& b = second->edges().get(i);
            EXPECT_EQ(a.from, b.from);
            EXPECT_EQ(a.to, b.to);
            EXPECT_EQ(a.weight, b.weight);
        }
    }
}

TEST(GraphGenerator, SparseRandomGraphWorksWithoutEnumeratingAllVertexPairs)
{
    GraphGenerationConfig config;
    config.vertices = 20000;
    config.random_edges = 41;
    const auto graph_result = generate_graph(config);
    ASSERT_EQ(graph_result.status, GenerationStatus::Success);
    const auto& graph = graph_result.graph;
    EXPECT_EQ(graph->vertex_count(), 20000);
    EXPECT_EQ(graph->edge_count(), 41);
}

TEST(GraphGenerator, GridConnectsHorizontalAndVerticalNeighborsWithPartialLastRow)
{
    GraphGenerationConfig config;
    config.topology = GraphTopology::Grid;
    config.kind = GraphKind::Directed;
    config.vertices = 8;
    config.grid_columns = 3;
    config.min_weight = config.max_weight = 2.5;
    const auto grid_result = generate_graph(config);
    ASSERT_EQ(grid_result.status, GenerationStatus::Success);
    const auto& grid = grid_result.graph;
    EXPECT_EQ(grid->edge_count(), 10);
    EXPECT_TRUE(grid->has_edge(0, 1));
    EXPECT_TRUE(grid->has_edge(0, 3));
    EXPECT_TRUE(grid->has_edge(4, 7));
    EXPECT_TRUE(grid->has_edge(6, 7));
    EXPECT_FALSE(grid->has_edge(2, 3));
    EXPECT_FALSE(grid->has_edge(3, 0));
    EXPECT_DOUBLE_EQ(grid->edges_between(0, 3).get_value().get(0).weight, 2.5);

    config.kind = GraphKind::Undirected;
    config.grid_columns = 1;
    const auto column_result = generate_graph(config);
    ASSERT_EQ(column_result.status, GenerationStatus::Success);
    const auto& column = column_result.graph;
    EXPECT_EQ(column->edge_count(), 7);
    EXPECT_TRUE(column->has_edge(1, 0));
    EXPECT_TRUE(column->has_edge(6, 7));
    EXPECT_FALSE(column->has_edge(1, 3));
}

TEST(GraphGenerator, TreeHasOneParentPerVertexAndAllVerticesReachableFromRoot)
{
    GraphGenerationConfig config;
    config.topology = GraphTopology::Tree;
    config.vertices = 30;
    config.min_weight = config.max_weight = 0;
    config.seed = 9;
    for (const auto kind : {GraphKind::Directed, GraphKind::Undirected})
    {
        config.kind = kind;
        const auto tree_result = generate_graph(config);
        ASSERT_EQ(tree_result.status, GenerationStatus::Success);
        const auto& tree = tree_result.graph;
        EXPECT_EQ(tree->edge_count(), config.vertices - 1);
        if (kind == GraphKind::Directed)
        {
            const auto* directed = dynamic_cast<const DirectedGraph<double>*>(tree.get());
            ASSERT_NE(directed, nullptr);
            EXPECT_EQ(directed->in_degree(0).get_value(), 0);
            for (int vertex = 1; vertex < config.vertices; ++vertex)
                EXPECT_EQ(directed->in_degree(vertex).get_value(), 1);
        }

        const auto paths = dijkstra_heap(*tree, 0);
        for (int vertex = 0; vertex < config.vertices; ++vertex)
        {
            ASSERT_EQ(paths.status(vertex), PathStatus::Finite);
            EXPECT_DOUBLE_EQ(paths.distance(vertex).value, 0);
        }
    }
}

TEST(GraphGenerator, SupportsEmptyAndSingleVertexGraphs)
{
    GraphGenerationConfig config;
    for (const auto topology : {GraphTopology::Random, GraphTopology::Grid, GraphTopology::Tree})
    {
        config.topology = topology;
        for (const int vertices : {0, 1})
        {
            config.vertices = vertices;
            const auto graph_result = generate_graph(config);
            ASSERT_EQ(graph_result.status, GenerationStatus::Success);
            const auto& graph = graph_result.graph;
            EXPECT_EQ(graph->vertex_count(), vertices);
            EXPECT_EQ(graph->edge_count(), 0);
        }
    }
}

TEST(GraphGenerator, RejectsInvalidParametersAndChecksCapacityBeforeAllocation)
{
    GraphGenerationConfig config;
    config.vertices = -1;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidVertexCount);

    config.vertices = 2;
    config.random_edges = 2;
    EXPECT_EQ(max_random_edges(2, GraphKind::Undirected), 1);
    EXPECT_EQ(max_random_edges(2, GraphKind::Directed), 2);
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidEdgeCount);
    config.random_edges = -1;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidEdgeCount);
    config.random_edges = 1;
    config.min_weight = 2;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidWeights);
    config.min_weight = 0;
    config.max_weight = std::numeric_limits<double>::infinity();
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidWeights);

    config.max_weight = 1;
    config.topology = GraphTopology::Grid;
    config.grid_columns = 3;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::InvalidColumns);
    config.vertices = std::numeric_limits<int>::max();
    config.grid_columns = 2;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::TooLarge);
    EXPECT_EQ(max_random_edges(config.vertices, config.kind), max_generated_edges);
}

TEST(GraphGenerator, RejectsGraphsBeyondPracticalLimitsBeforeAllocation)
{
    GraphGenerationConfig config;
    config.vertices = max_generated_vertices + 1;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::TooLarge);

    config.vertices = 10000; // пар вершин ~5·10^7, больше предела рёбер
    config.random_edges = max_generated_edges + 1;
    EXPECT_EQ(generate_graph(config).status, GenerationStatus::TooLarge);
    config.random_edges = max_generated_edges;
    EXPECT_EQ(graph_generator_detail::validate<double>(config), GenerationStatus::Success);
}

TEST(GraphGenerator, GeneratesIntegerWeightsInInclusiveRange)
{
    GraphGenerationConfig config;
    config.kind = GraphKind::Directed;
    config.vertices = 30;
    config.random_edges = 300;
    config.min_weight = 1;
    config.max_weight = 3;
    config.seed = 5;
    const auto result = generate_graph<int>(config);
    ASSERT_EQ(result.status, GenerationStatus::Success);
    const auto& graph = result.graph;
    ASSERT_EQ(graph->edge_count(), 300);
    bool seen[4] = {false, false, false, false};
    for (int i = 0; i < graph->edge_count(); ++i) {
        const int weight = graph->edges().get(i).weight;
        ASSERT_GE(weight, 1);
        ASSERT_LE(weight, 3);
        seen[weight] = true;
    }
    EXPECT_TRUE(seen[1] && seen[2] && seen[3]); // обе границы достижимы

    // Целые веса требуют целых границ, помещающихся в тип.
    config.max_weight = 2.5;
    EXPECT_EQ(generate_graph<int>(config).status, GenerationStatus::InvalidWeights);
    config.max_weight = 3'000'000'000.0;
    EXPECT_EQ(generate_graph<int>(config).status, GenerationStatus::InvalidWeights);
    EXPECT_EQ(generate_graph<long long>(config).status, GenerationStatus::Success);
}
