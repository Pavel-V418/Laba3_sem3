#pragma once

#include <cstdint>
#include <limits>
#include <stdexcept>

#include "algorithms/dijkstra.h"
#include "benchmark/timer.h"
#include "generator/graph_generator.h"

enum class GraphDensity { Sparse, Dense };

struct DijkstraBenchmarkConfig {
    int min_vertices = 100;
    int max_vertices = 1000;
    int vertex_step = 300;
    int repetitions = 5;
    std::uint64_t seed = 42;
};

struct BenchmarkTiming {
    double min_ms;
    double median_ms;
    double max_ms;
};

struct DijkstraBenchmarkRow {
    GraphKind kind;
    GraphDensity density;
    int vertices;
    int edges;
    std::uint64_t seed;
    int source;
    int reachable_vertices;
    DijkstraMethod method;
    int repetitions;
    BenchmarkTiming timing;
};

enum class BenchmarkStatus { Success, InvalidRange, InvalidStep, InvalidRepetitions, TooManyEdges };

struct BenchmarkResult {
    BenchmarkStatus status;
    MutableArraySequence<DijkstraBenchmarkRow> rows;
};

namespace dijkstra_benchmark_detail {

inline std::uint64_t edge_count(int vertices, GraphKind kind, GraphDensity density)
{
    const auto count = static_cast<std::uint64_t>(vertices);
    const auto possible = count * (count - 1) / (kind == GraphKind::Directed ? 1 : 2);
    const auto dense_edges = (possible + 1) / 2;
    const auto sparse_limit = dense_edges == 0 ? 0 : dense_edges - 1;
    const auto sparse_edges = 3 * count < sparse_limit ? 3 * count : sparse_limit;
    return density == GraphDensity::Dense ? dense_edges : sparse_edges;
}

inline void verify_distances(const ShortestPaths<double>& expected, const ShortestPaths<double>& actual)
{
    for (int index = 0; index < expected.vertex_count(); ++index)
    {
        const int vertex = expected.vertex_id(index);
        const auto status = expected.status(vertex);
        if (status != actual.status(vertex) ||
            (status == PathStatus::Finite && expected.distance(vertex).value != actual.distance(vertex).value))
            throw std::logic_error("The Dijkstra implementations disagree.");
    }
}

inline double time_search(const Graph<double>& graph, int source, DijkstraMethod method,
                          const ShortestPaths<double>& expected)
{
    const Timer timer;
    const auto result = dijkstra(graph, source, method);
    const double elapsed = timer.elapsed_ms();
    verify_distances(expected, result);
    return elapsed;
}

inline BenchmarkTiming summarize(DynamicArray<double>& times)
{
    const int count = times.get_size();
    for (int i = 1; i < count; ++i)
    {
        const double value = times.get(i);
        int position = i;
        while (position > 0 && times.get(position - 1) > value)
        {
            times.set(times.get(position - 1), position);
            --position;
        }
        times.set(value, position);
    }

    const int middle = count / 2;
    const double median = count % 2 == 0
        ? (times.get(middle - 1) + times.get(middle)) / 2.0
        : times.get(middle);
    return {times.get(0), median, times.get(count - 1)};
}

inline void benchmark_graph(const DijkstraBenchmarkConfig& config, int vertices, GraphKind kind,
                            GraphDensity density, MutableArraySequence<DijkstraBenchmarkRow>& rows)
{
    GraphGenerationConfig generation;
    generation.kind = kind;
    generation.vertices = vertices;
    generation.random_edges = static_cast<int>(edge_count(vertices, kind, density));
    generation.min_weight = 1;
    generation.max_weight = 100;
    generation.seed = config.seed;
    const auto generated = generate_graph(generation);
    if (generated.status != GenerationStatus::Success)
        throw std::logic_error("Invalid generated benchmark configuration");
    const auto& graph = generated.graph;
    const int source = 0;

    // Перед замерами запускаем обе реализации и проверяем совпадение результатов.
    const auto expected = dijkstra_scan(*graph, source);
    verify_distances(expected, dijkstra_heap(*graph, source));
    int reachable = 0;
    for (int index = 0; index < expected.vertex_count(); ++index)
    {
        if (expected.status(expected.vertex_id(index)) != PathStatus::Unreachable)
            ++reachable;
    }

    DynamicArray<double> scan_times(config.repetitions);
    DynamicArray<double> heap_times(config.repetitions);
    for (int repeat = 0; repeat < config.repetitions; ++repeat)
    {
        const auto measure_scan = [&] {
            scan_times.set(time_search(*graph, source, DijkstraMethod::Scan, expected), repeat);
        };
        const auto measure_heap = [&] {
            heap_times.set(time_search(*graph, source, DijkstraMethod::Heap, expected), repeat);
        };
        if (repeat % 2 == 0)
        {
            measure_scan();
            measure_heap();
        }
        else
        {
            measure_heap();
            measure_scan();
        }
    }

    rows.append({kind, density, vertices, graph->edge_count(), config.seed, source, reachable,
                 DijkstraMethod::Scan, config.repetitions, summarize(scan_times)});
    rows.append({kind, density, vertices, graph->edge_count(), config.seed, source, reachable,
                 DijkstraMethod::Heap, config.repetitions, summarize(heap_times)});
}

} // Пространство имён dijkstra_benchmark_detail

inline BenchmarkResult run_dijkstra_benchmark(const DijkstraBenchmarkConfig& config)
{
    if (config.min_vertices < 1 || config.max_vertices < config.min_vertices)
        return {BenchmarkStatus::InvalidRange, {}};
    if (config.vertex_step < 1)
        return {BenchmarkStatus::InvalidStep, {}};
    if (config.repetitions < 1)
        return {BenchmarkStatus::InvalidRepetitions, {}};

    const int largest = config.max_vertices - (config.max_vertices - config.min_vertices) % config.vertex_step;
    // Самый большой граф замера должен укладываться в пределы генератора.
    if (largest > max_generated_vertices ||
        dijkstra_benchmark_detail::edge_count(largest, GraphKind::Directed, GraphDensity::Dense) >
            static_cast<std::uint64_t>(max_generated_edges))
        return {BenchmarkStatus::TooManyEdges, {}};

    constexpr GraphKind kinds[] = {GraphKind::Directed, GraphKind::Undirected};
    constexpr GraphDensity densities[] = {GraphDensity::Sparse, GraphDensity::Dense};
    BenchmarkResult result{BenchmarkStatus::Success, {}};
    for (int vertices = config.min_vertices; ; vertices += config.vertex_step)
    {
        for (auto kind : kinds)
        {
            for (auto density : densities)
                dijkstra_benchmark_detail::benchmark_graph(config, vertices, kind, density, result.rows);
        }
        if (vertices == largest)
            break;
    }
    return result;
}
