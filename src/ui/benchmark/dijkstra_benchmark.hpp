#pragma once

#include <limits>
#include <stdexcept>

#include "algorithms/dijkstra.hpp"
#include "ui/benchmark/timer.hpp"
#include "ui/generator/graph_generator.hpp"


enum class GraphDensity { Sparse, Dense };

struct DijkstraBenchmarkConfig {
    int min_vertices = 100;
    int max_vertices = 1000;
    int vertex_step = 300;
    int repetitions = 5;
    long long seed = 42;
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
    long long seed;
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

inline long long edge_count(int vertices, GraphKind kind, GraphDensity density);

inline void verify_distances(const ShortestPaths<double>& expected, const ShortestPaths<double>& actual);

inline double time_search(const Graph<double>& graph, int source, DijkstraMethod method,
                          const ShortestPaths<double>& expected);

inline BenchmarkTiming summarize(DynamicArray<double>& times);

inline void benchmark_graph(const DijkstraBenchmarkConfig& config, int vertices, GraphKind kind,
                            GraphDensity density, MutableArraySequence<DijkstraBenchmarkRow>& rows);

} // Пространство имён dijkstra_benchmark_detail

inline BenchmarkResult run_dijkstra_benchmark(const DijkstraBenchmarkConfig& config);

#include "dijkstra_benchmark.tpp"
