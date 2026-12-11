#include "ui/benchmark_menu.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <string>

#include "ui/benchmark/dijkstra_benchmark.hpp"
#include "ui/console_input.hpp"

namespace {

enum class CsvStatus { Saved, OpenFailed, WriteFailed };

CsvStatus SaveBenchmarkCsv(const std::string& path, const MutableArraySequence<DijkstraBenchmarkRow>& rows)
{
    std::ofstream out(path);
    if (!out)
        return CsvStatus::OpenFailed;

    out.imbue(std::locale::classic());
    out << "build,topology,kind,density,vertices,edges,seed,source,reachable_vertices,algorithm,repetitions,"
           "min_ms,median_ms,max_ms\n";
    out << std::fixed << std::setprecision(6);

    for (int i = 0; i < rows.get_length(); ++i)
    {
        const auto& row = rows.get(i);
        out << LABA3_BUILD_CONFIG << ",random,"
            << (row.kind == GraphKind::Directed ? "directed" : "undirected") << ','
            << (row.density == GraphDensity::Sparse ? "sparse" : "dense") << ','
            << row.vertices << ',' << row.edges << ',' << row.seed << ',' << row.source << ','
            << row.reachable_vertices << ','
            << (row.method == DijkstraMethod::Scan ? "linear_scan" : "binary_heap") << ','
            << row.repetitions << ',' << row.timing.min_ms << ',' << row.timing.median_ms << ','
            << row.timing.max_ms << '\n';
    }
    out.close();
    return out ? CsvStatus::Saved : CsvStatus::WriteFailed;
}

} // Безымянное пространство имён

void RunBenchmarkMenu()
{
    DijkstraBenchmarkConfig config;
    std::cout << "Dijkstra benchmark (" << LABA3_BUILD_CONFIG << " build)\n"
              << "Directed and undirected random graphs, sparse and dense.\n"
              << "Smallest vertex count [100]: ";
    config.min_vertices = ReadIntOrDefault(config.min_vertices);
    std::cout << "Largest vertex count [1000]: ";
    config.max_vertices = ReadIntOrDefault(config.max_vertices);
    std::cout << "Vertex step [300]: ";
    config.vertex_step = ReadIntOrDefault(config.vertex_step);
    std::cout << "Measured runs per algorithm [5]: ";
    config.repetitions = ReadIntOrDefault(config.repetitions);
    std::cout << "Seed (nonnegative integer, e.g. 42): ";
    config.seed = ReadNonnegativeLongLong();
    std::cout << "CSV output path [dijkstra_benchmark.csv] (overwrites the specified file): ";
    std::string path = Trim(ReadLine());
    if (path.empty())
        path = "dijkstra_benchmark.csv";

    std::cout << "Running benchmark...\n" << std::flush;
    const auto result = run_dijkstra_benchmark(config);
    switch (result.status) {
        case BenchmarkStatus::Success: break;
        case BenchmarkStatus::InvalidRange:
            std::cout << "Invalid vertex range.\n";
            return;
        case BenchmarkStatus::InvalidStep:
            std::cout << "Vertex step must be positive.\n";
            return;
        case BenchmarkStatus::InvalidRepetitions:
            std::cout << "Repetition count must be positive.\n";
            return;
        case BenchmarkStatus::TooManyEdges:
            std::cout << "Too many edges. Reduce the benchmark size.\n";
            return;
    }
    std::cout << "Benchmark completed: " << result.rows.get_length() << " rows.\n";
    switch (SaveBenchmarkCsv(path, result.rows)) {
        case CsvStatus::Saved:
            std::cout << "Saved CSV to " << path << ".\n";
            break;
        case CsvStatus::OpenFailed:
            std::cout << "Could not open CSV file: " << path << '\n';
            break;
        case CsvStatus::WriteFailed:
            std::cout << "Could not finish writing CSV file: " << path << '\n';
            break;
    }
}
