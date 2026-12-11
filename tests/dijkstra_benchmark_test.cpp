#include <cmath>
#include <gtest/gtest.h>

#include "ui/benchmark/dijkstra_benchmark.hpp"

TEST(DijkstraBenchmark, MeasuresBothMethodsOnTheSameInputs)
{
    const DijkstraBenchmarkConfig config{20, 24, 3, 2, 73};
    const auto result = run_dijkstra_benchmark(config);
    ASSERT_EQ(result.status, BenchmarkStatus::Success);
    const auto& rows = result.rows;
    ASSERT_EQ(rows.get_length(), 16);

    int index = 0;
    for (int vertices : {20, 23})
    {
        for (auto kind : {GraphKind::Directed, GraphKind::Undirected})
        {
            for (auto density : {GraphDensity::Sparse, GraphDensity::Dense})
            {
                const auto& scan = rows.get(index++);
                const auto& heap = rows.get(index++);
                const int possible = vertices * (vertices - 1) / (kind == GraphKind::Directed ? 1 : 2);
                const int edges = density == GraphDensity::Dense ? (possible + 1) / 2 : 3 * vertices;
                EXPECT_EQ(scan.method, DijkstraMethod::Scan);
                EXPECT_EQ(heap.method, DijkstraMethod::Heap);
                EXPECT_EQ(scan.reachable_vertices, heap.reachable_vertices);

                for (const auto* row : {&scan, &heap})
                {
                    EXPECT_EQ(row->kind, kind);
                    EXPECT_EQ(row->density, density);
                    EXPECT_EQ(row->vertices, vertices);
                    EXPECT_EQ(row->edges, edges);
                    EXPECT_EQ(row->seed, config.seed);
                    EXPECT_EQ(row->source, 0);
                    EXPECT_GE(row->reachable_vertices, 1);
                    EXPECT_LE(row->reachable_vertices, vertices);
                    EXPECT_EQ(row->repetitions, 2);
                    EXPECT_GE(row->timing.min_ms, 0);
                    EXPECT_LE(row->timing.min_ms, row->timing.median_ms);
                    EXPECT_LE(row->timing.median_ms, row->timing.max_ms);
                    EXPECT_TRUE(std::isfinite(row->timing.max_ms));
                }
            }
        }
    }
}

TEST(DijkstraBenchmark, SummarizesOddAndEvenSampleCounts)
{
    const double odd_samples[] = {4, 2, 8};
    DynamicArray<double> odd(odd_samples, 3);
    const auto odd_summary = dijkstra_benchmark_detail::summarize(odd);
    EXPECT_DOUBLE_EQ(odd_summary.min_ms, 2);
    EXPECT_DOUBLE_EQ(odd_summary.median_ms, 4);
    EXPECT_DOUBLE_EQ(odd_summary.max_ms, 8);

    const double even_samples[] = {8, 2, 6, 4};
    DynamicArray<double> even(even_samples, 4);
    const auto even_summary = dijkstra_benchmark_detail::summarize(even);
    EXPECT_DOUBLE_EQ(even_summary.min_ms, 2);
    EXPECT_DOUBLE_EQ(even_summary.median_ms, 5);
    EXPECT_DOUBLE_EQ(even_summary.max_ms, 8);
}

TEST(DijkstraBenchmark, HandlesSingleVertexAndRepeat)
{
    const auto result = run_dijkstra_benchmark({1, 1, 1, 1, 0});
    ASSERT_EQ(result.status, BenchmarkStatus::Success);
    const auto& rows = result.rows;
    ASSERT_EQ(rows.get_length(), 8);
    for (int index = 0; index < rows.get_length(); ++index)
    {
        const auto& row = rows.get(index);
        EXPECT_EQ(row.edges, 0);
        EXPECT_EQ(row.reachable_vertices, 1);
        EXPECT_EQ(row.repetitions, 1);
        EXPECT_DOUBLE_EQ(row.timing.min_ms, row.timing.median_ms);
        EXPECT_DOUBLE_EQ(row.timing.median_ms, row.timing.max_ms);
    }
}

TEST(DijkstraBenchmark, RejectsInvalidConfigBeforeGeneration)
{
    EXPECT_EQ(run_dijkstra_benchmark((DijkstraBenchmarkConfig{0, 20, 3, 2, 0})).status, BenchmarkStatus::InvalidRange);
    EXPECT_EQ(run_dijkstra_benchmark((DijkstraBenchmarkConfig{10, 9, 3, 2, 0})).status, BenchmarkStatus::InvalidRange);
    EXPECT_EQ(run_dijkstra_benchmark((DijkstraBenchmarkConfig{10, 20, 0, 2, 0})).status, BenchmarkStatus::InvalidStep);
    EXPECT_EQ(run_dijkstra_benchmark((DijkstraBenchmarkConfig{10, 20, 3, 0, 0})).status, BenchmarkStatus::InvalidRepetitions);
    EXPECT_EQ(run_dijkstra_benchmark((DijkstraBenchmarkConfig{100000, 100000, 1, 1, 0})).status, BenchmarkStatus::TooManyEdges);
}
