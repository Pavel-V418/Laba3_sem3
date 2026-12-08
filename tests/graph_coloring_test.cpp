#include <gtest/gtest.h>

#include "algorithms/graph_coloring.h"

namespace {

template<class Weight, class T>
void ExpectProperColoring(const Graph<Weight, T>& graph, const GraphColoring& coloring)
{
    ASSERT_EQ(coloring.status(), ColoringStatus::Success);
    ASSERT_EQ(coloring.colors().get_size(), graph.vertex_count());
    int greatest_color = 0;
    for (int index = 0; index < graph.vertex_count(); ++index)
    {
        const int color = coloring.color(graph.vertex_at(index).id).get_value();
        EXPECT_GE(color, 1);
        EXPECT_LE(color, coloring.color_count());
        if (color > greatest_color)
            greatest_color = color;
    }
    EXPECT_EQ(greatest_color, coloring.color_count());

    for (int index = 0; index < graph.edge_count(); ++index)
    {
        const auto& edge = graph.edges().get(index);
        EXPECT_NE(coloring.color(edge.from).get_value(), coloring.color(edge.to).get_value());
    }
}

} // Безымянное пространство имён

TEST(GraphColoring, TriangleRequiresThreeColors)
{
    UndirectedGraph<int> graph(3);
    graph.add_edge(0, 1, 1);
    graph.add_edge(1, 2, 1);
    graph.add_edge(2, 0, 1);

    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 3);
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, TreeInParentFirstOrderUsesTwoColors)
{
    UndirectedGraph<int> graph(6);
    graph.add_edge(0, 1, 1);
    graph.add_edge(0, 2, 1);
    graph.add_edge(1, 3, 1);
    graph.add_edge(1, 4, 1);
    graph.add_edge(4, 5, 1);

    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 2);
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, ReusesColorsAcrossComponentsAndHandlesParallelEdges)
{
    UndirectedGraph<double> graph(5);
    graph.add_edge(0, 1, 0);
    graph.add_edge(0, 1, 4.5);
    graph.add_edge(2, 3, 3.25);

    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 2);
    EXPECT_EQ(coloring.colors().get(4), 1);
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, UsesZeroColorsForEmptyGraphAndOneForIsolatedVertices)
{
    const UndirectedGraph<int> empty(0);
    const auto empty_coloring = greedy_color(empty);
    EXPECT_EQ(empty_coloring.color_count(), 0);
    ExpectProperColoring(empty, empty_coloring);

    const UndirectedGraph<int> isolated(3);
    const auto coloring = greedy_color(isolated);
    EXPECT_EQ(coloring.color_count(), 1);
    ExpectProperColoring(isolated, coloring);
}

TEST(GraphColoring, GreedyVertexOrderMayUseMoreThanTheMinimum)
{
    UndirectedGraph<int> graph(4);
    graph.add_edge(0, 2, 1);
    graph.add_edge(2, 3, 1);
    graph.add_edge(3, 1, 1);

    // Путь двудольный. При обходе 0, 1, 2, 3 вершина 3 уже соседствует с двумя использованными цветами.
    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 3);
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, ReportsSelfLoopsAndCanRecolorAfterRemoval)
{
    UndirectedGraph<int> graph(2);
    const auto loop = graph.add_edge(1, 1, 0).id;
    EXPECT_EQ(greedy_color(graph).status(), ColoringStatus::SelfLoop);

    ASSERT_TRUE(graph.remove_edge(loop));
    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 1);
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, ColorsByVertexIdAfterVertexRemoval)
{
    UndirectedGraph<int, char> graph(5);
    graph.add_edge(1, 3, 1);
    graph.add_edge(3, 4, 1);
    ASSERT_TRUE(graph.remove_vertex(0));
    ASSERT_TRUE(graph.remove_vertex(2));

    const auto coloring = greedy_color(graph);
    EXPECT_EQ(coloring.color_count(), 2);
    EXPECT_EQ(coloring.color(4).get_value(), 1);
    EXPECT_FALSE(coloring.color(2).has_value());
    ExpectProperColoring(graph, coloring);
}

TEST(GraphColoring, AcceptsOnlyUndirectedGraphs)
{
    using ColorFunction = decltype(&greedy_color<int, int>);
    static_assert(std::is_invocable_v<ColorFunction, const UndirectedGraph<int>&>);
    static_assert(!std::is_invocable_v<ColorFunction, const DirectedGraph<int>&>);
}
