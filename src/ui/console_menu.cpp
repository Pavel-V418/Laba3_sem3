#include "ui/console_menu.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <type_traits>

#include "algorithms/dijkstra.h"
#include "algorithms/graph_coloring.h"
#include "campus/delivery.h"
#include "generator/graph_generator.h"
#include "ui/benchmark_menu.h"
#include "ui/campus_menu.h"
#include "ui/console_input.h"

namespace {

// Текущий граф меню. Заполнен ровно один указатель: граф с целыми или с вещественными весами.
// Оба указателя пусты только у результата неудачной генерации.
struct ConsoleGraph {
    std::unique_ptr<Graph<int>> integer;
    std::unique_ptr<Graph<double>> real;

    bool has_graph() const { return integer || real; }
};

// Вызывает action для того графа, который сейчас выбран. Сами действия написаны шаблонами по типу веса.
template<class Action>
void WithGraph(ConsoleGraph& graph, Action action)
{
    if (graph.integer)
        action(*graph.integer);
    else
        action(*graph.real);
}

template<class Weight>
ConsoleGraph WrapGraph(std::unique_ptr<Graph<Weight>> graph)
{
    ConsoleGraph result;
    if constexpr (std::is_same_v<Weight, int>)
        result.integer = std::move(graph);
    else
        result.real = std::move(graph);
    return result;
}

const char* GraphKindName(GraphKind kind)
{
    return kind == GraphKind::Directed ? "directed" : "undirected";
}

template<class Weight>
const char* WeightTypeName()
{
    return std::is_integral_v<Weight> ? "integer" : "real";
}

enum class WeightType { Integer, Real };

WeightType ReadWeightType()
{
    std::cout << "Weight type (1 = integer, 2 = real): ";
    return ReadIntInRange(1, 2) == 1 ? WeightType::Integer : WeightType::Real;
}

// Чтение веса нужного типа (веса неотрицательны)
template<class Weight>
Weight ReadWeight()
{
    if constexpr (std::is_integral_v<Weight>)
        return ReadIntInRange(0, std::numeric_limits<int>::max());
    else
        return ReadNonnegativeDouble();
}

template<class Weight>
void PrintMenu(const Graph<Weight>& graph)
{
    std::cout << "\nGraph: " << GraphKindName(graph.kind())
              << ", weights: " << WeightTypeName<Weight>()
              << ", vertices: " << graph.vertex_count()
              << ", edges: " << graph.edge_count() << '\n'
              << "1. Create or replace graph\n"
              << "2. Show graph\n"
              << "3. Add vertex\n"
              << "4. Remove vertex\n"
              << "5. Add edge\n"
              << "6. Remove edge\n"
              << "7. Change edge weight\n"
              << "8. Find shortest paths\n"
              << "9. Campus delivery\n"
              << "10. Generate or replace graph\n"
              << "11. Color undirected graph\n"
              << "12. Benchmark Dijkstra and export CSV\n"
              << "0. Exit\n"
              << "Choice: ";
}

GraphKind ReadGraphKind()
{
    std::cout << "Graph type (1 = directed, 2 = undirected): ";
    return ReadIntInRange(1, 2) == 1 ? GraphKind::Directed : GraphKind::Undirected;
}

ConsoleGraph ReadGraph()
{
    const auto weight_type = ReadWeightType();
    const auto kind = ReadGraphKind();
    std::cout << "Vertex count (0.." << max_generated_vertices << "): ";
    const int count = ReadIntInRange(0, max_generated_vertices);
    if (weight_type == WeightType::Integer)
        return WrapGraph(make_graph<int>(count, kind));
    return WrapGraph(make_graph<double>(count, kind));
}

// Пустой ConsoleGraph, если параметры генерации не подошли.
template<class Weight>
ConsoleGraph ReadGeneratedGraph()
{
    GraphGenerationConfig config;
    std::cout << "Topology (1 = random, 2 = grid, 3 = tree): ";
    const int topology = ReadIntInRange(1, 3);
    if (topology == 2)
        config.topology = GraphTopology::Grid;
    else if (topology == 3)
        config.topology = GraphTopology::Tree;

    config.kind = ReadGraphKind();
    std::cout << "Vertex count (0.." << max_generated_vertices << "): ";
    config.vertices = ReadIntInRange(0, max_generated_vertices);

    if (config.topology == GraphTopology::Random)
    {
        const int limit = max_random_edges(config.vertices, config.kind);
        std::cout << "Edge count (0.." << limit << "): ";
        config.random_edges = ReadIntInRange(0, limit);
    }
    else if (config.topology == GraphTopology::Grid && config.vertices > 0)
    {
        std::cout << "Grid columns (1.." << config.vertices << "): ";
        config.grid_columns = ReadIntInRange(1, config.vertices);
    }

    std::cout << "Minimum weight: ";
    const Weight min_weight = ReadWeight<Weight>();
    std::cout << "Maximum weight (at least " << min_weight << "): ";
    Weight max_weight = ReadWeight<Weight>();
    while (max_weight < min_weight)
    {
        std::cout << "Maximum weight must be at least " << min_weight << ": ";
        max_weight = ReadWeight<Weight>();
    }
    config.min_weight = static_cast<double>(min_weight);
    config.max_weight = static_cast<double>(max_weight);

    std::cout << "Seed (nonnegative integer): ";
    config.seed = ReadUInt64();
    auto generated = generate_graph<Weight>(config);
    switch (generated.status) {
        case GenerationStatus::Success: break;
        case GenerationStatus::InvalidVertexCount:
            std::cout << "Invalid vertex count.\n";
            return {};
        case GenerationStatus::InvalidWeights:
            std::cout << "Invalid weight range.\n";
            return {};
        case GenerationStatus::InvalidEdgeCount:
            std::cout << "Invalid edge count.\n";
            return {};
        case GenerationStatus::InvalidColumns:
            std::cout << "Invalid grid width.\n";
            return {};
        case GenerationStatus::TooManyEdges:
            std::cout << "Too many edges for this graph.\n";
            return {};
        case GenerationStatus::TooLarge:
            std::cout << "Graph is too large (at most " << max_generated_vertices << " vertices and "
                      << max_generated_edges << " edges).\n";
            return {};
    }
    std::cout << "Generated " << generated.graph->vertex_count() << " vertices and " << generated.graph->edge_count()
              << " edges with seed " << config.seed << ".\n";
    return WrapGraph(std::move(generated.graph));
}

ConsoleGraph ReadGeneratedGraph()
{
    if (ReadWeightType() == WeightType::Integer)
        return ReadGeneratedGraph<int>();
    return ReadGeneratedGraph<double>();
}

// Пустой Option, если в графе нет вершин (выбирать не из чего).
template<class Weight>
Option<int> ReadVertex(const Graph<Weight>& graph, const char* prompt, bool allow_all = false)
{
    if (graph.vertex_count() == 0) {
        std::cout << "Add a vertex or create a nonempty graph first.\n";
        return {};
    }

    std::cout << prompt << (allow_all ? " ID (-1 = show all distances): " : " ID: ");
    while (true)
    {
        const int id = ReadInt();
        if (graph.has_vertex(id) || (allow_all && id == -1))
            return id;
        std::cout << "Vertex " << id << " was not found. Enter a vertex ID: ";
    }
}

template<class Weight>
void ShowGraph(const Graph<Weight>& graph)
{
    if (graph.vertex_count() == 0)
        std::cout << "No vertices.\n";
    else
    {
        std::cout << "Vertex IDs:";
        for (int index = 0; index < graph.vertex_count(); ++index)
            std::cout << ' ' << graph.vertex_at(index).id;
        std::cout << '\n';
    }

    const auto& edges = graph.edges();
    if (edges.get_size() == 0)
        std::cout << "No edges.\n";

    const char* connection = graph.kind() == GraphKind::Directed ? " -> " : " -- ";
    for (int i = 0; i < edges.get_size(); ++i)
    {
        const auto& edge = edges.get(i);
        std::cout << '#' << edge.id << ": " << edge.from << connection << edge.to
                  << ", weight: " << edge.weight << '\n';
    }
}

template<class Weight>
void AddEdge(Graph<Weight>& graph)
{
    const auto from = ReadVertex(graph, "Start vertex");
    if (!from.has_value())
        return;
    const auto to = ReadVertex(graph, "End vertex");
    if (!to.has_value())
        return;
    std::cout << "Weight: ";
    const auto result = graph.add_edge(from.get_value(), to.get_value(), ReadWeight<Weight>());
    if (result.status != EdgeEditStatus::Success) {
        std::cout << (result.status == EdgeEditStatus::InvalidWeight ? "Invalid weight.\n" : "Vertex not found.\n");
        return;
    }
    std::cout << "Added edge #" << result.id << ".\n";
}

template<class Weight>
void RemoveEdge(Graph<Weight>& graph)
{
    if (graph.edge_count() == 0)
    {
        std::cout << "No edges to remove.\n";
        return;
    }

    std::cout << "Edge ID: ";
    const int id = ReadIntInRange(1, std::numeric_limits<int>::max());
    if (graph.remove_edge(id))
        std::cout << "Removed edge #" << id << ".\n";
    else
        std::cout << "Edge #" << id << " was not found.\n";
}

template<class Weight>
void ChangeWeight(Graph<Weight>& graph)
{
    if (graph.edge_count() == 0)
    {
        std::cout << "No edges to edit.\n";
        return;
    }

    std::cout << "Edge ID: ";
    const int id = ReadIntInRange(1, std::numeric_limits<int>::max());
    const auto edge = graph.edge(id);
    if (!edge.has_value()) {
        std::cout << "Edge #" << id << " was not found.\n";
        return;
    }
    std::cout << "Current weight: " << edge.get_value().weight << ". New weight: ";
    if (graph.set_edge_weight(id, ReadWeight<Weight>()) != EdgeEditStatus::Success) {
        std::cout << "Could not update edge weight.\n";
        return;
    }
    std::cout << "Updated edge #" << id << ".\n";
}

template<class Weight>
void PrintDistance(const ShortestPaths<Weight>& paths, int target)
{
    const auto distance = paths.distance(target);
    switch (distance.status)
    {
        case PathStatus::Finite:
            std::cout << distance.value;
            break;
        case PathStatus::Unreachable:
            std::cout << "unreachable";
            break;
        case PathStatus::UnknownSource:
            std::cout << "unknown starting vertex";
            break;
        case PathStatus::UnknownVertex:
            std::cout << "unknown vertex";
            break;
        case PathStatus::Overflow:
            std::cout << "distance exceeds the supported range";
            break;
    }
}

template<class Weight>
void FindShortestPaths(const Graph<Weight>& graph)
{
    const auto source_choice = ReadVertex(graph, "Start vertex");
    if (!source_choice.has_value())
        return;
    const auto target_choice = ReadVertex(graph, "Target vertex", true);
    if (!target_choice.has_value())
        return;
    const int source = source_choice.get_value();
    const int target = target_choice.get_value();
    std::cout << "Dijkstra version (1 = linear scan, 2 = binary heap): ";
    const bool use_scan = ReadIntInRange(1, 2) == 1;
    const auto method = use_scan ? DijkstraMethod::Scan : DijkstraMethod::Heap;
    const auto paths = dijkstra(graph, source, method);
    std::cout << "Dijkstra (" << (use_scan ? "linear scan" : "binary heap") << ")\n";

    if (target == -1)
    {
        std::cout << "Distances from " << source << ":\n";
        for (int index = 0; index < paths.vertex_count(); ++index)
        {
            const int vertex = paths.vertex_id(index);
            std::cout << "  " << vertex << ": ";
            PrintDistance(paths, vertex);
            std::cout << '\n';
        }
        return;
    }

    std::cout << "Distance from " << source << " to " << target << ": ";
    PrintDistance(paths, target);
    std::cout << '\n';
    const auto route = paths.path_to(target);
    if (route.status == PathStatus::Finite)
    {
        std::cout << "Path: " << route.value.get(0);
        for (int index = 1; index < route.value.get_size(); ++index)
            std::cout << " -> " << route.value.get(index);
        std::cout << '\n';
    }
}

template<class Weight>
void ColorGraph(const Graph<Weight>& graph)
{
    const auto* undirected = dynamic_cast<const UndirectedGraph<Weight>*>(&graph);
    if (!undirected) {
        std::cout << "Coloring requires an undirected graph.\n";
        return;
    }
    const auto coloring = greedy_color(*undirected);
    if (coloring.status() == ColoringStatus::SelfLoop) {
        std::cout << "A graph with a self-loop cannot be properly colored.\n";
        return;
    }
    std::cout << "Colors used: " << coloring.color_count() << '\n';
    for (int index = 0; index < graph.vertex_count(); ++index)
    {
        const int id = graph.vertex_at(index).id;
        std::cout << "Vertex " << id << ": color " << coloring.color(id).get_value() << '\n';
    }
}

} // Безымянное пространство имён

void RunConsoleMenu()
{
    auto graph = WrapGraph(make_graph<double>(0, GraphKind::Directed));
    campus::CampusMap campus_map;
    std::cout << std::setprecision(std::numeric_limits<double>::digits10);
    while (true)
    {
        WithGraph(graph, [](auto& current) { PrintMenu(current); });
        try
        {
            switch (ReadIntInRange(0, 12))
            {
                case 0:
                    return;
                case 1:
                    graph = ReadGraph();
                    std::cout << "Graph created.\n";
                    break;
                case 2:
                    WithGraph(graph, [](auto& current) { ShowGraph(current); });
                    break;
                case 3:
                    WithGraph(graph, [](auto& current) {
                        const int vertex = current.add_vertex();
                        std::cout << "Added vertex " << vertex << ".\n";
                    });
                    break;
                case 4:
                    WithGraph(graph, [](auto& current) {
                        const auto choice = ReadVertex(current, "Vertex to remove");
                        if (!choice.has_value())
                            return;
                        const int vertex = choice.get_value();
                        current.remove_vertex(vertex);
                        std::cout << "Removed vertex " << vertex << " and its incident edges.\n";
                    });
                    break;
                case 5:
                    WithGraph(graph, [](auto& current) { AddEdge(current); });
                    break;
                case 6:
                    WithGraph(graph, [](auto& current) { RemoveEdge(current); });
                    break;
                case 7:
                    WithGraph(graph, [](auto& current) { ChangeWeight(current); });
                    break;
                case 8:
                    WithGraph(graph, [](auto& current) { FindShortestPaths(current); });
                    break;
                case 9:
                    RunCampusMenu(campus_map);
                    break;
                case 10:
                {
                    auto generated = ReadGeneratedGraph();
                    if (generated.has_graph())
                        graph = std::move(generated);
                    break;
                }
                case 11:
                    WithGraph(graph, [](auto& current) { ColorGraph(current); });
                    break;
                case 12:
                    RunBenchmarkMenu();
                    break;
            }
        }
        catch (const InputClosedException&)
        {
            std::cout << "\nInput closed.\n";
            return;
        }
        catch (const std::exception& error)
        {
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}
