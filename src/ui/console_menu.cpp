#include "ui/console_menu.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>

#include "algorithms/dijkstra.h"
#include "algorithms/graph_coloring.h"
#include "campus/delivery.h"
#include "generator/graph_generator.h"
#include "ui/benchmark_menu.h"
#include "ui/campus_menu.h"
#include "ui/console_input.h"

namespace {

using ConsoleGraph = Graph<double>;

const char* GraphKindName(GraphKind kind)
{
    return kind == GraphKind::Directed ? "directed" : "undirected";
}

void PrintMenu(const ConsoleGraph& graph)
{
    std::cout << "\nGraph: " << GraphKindName(graph.kind())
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

std::unique_ptr<ConsoleGraph> ReadGraph()
{
    const auto kind = ReadGraphKind();
    std::cout << "Vertex count: ";
    const int count = ReadIntInRange(0, std::numeric_limits<int>::max());
    return make_graph<double>(count, kind);
}

std::unique_ptr<ConsoleGraph> ReadGeneratedGraph()
{
    GraphGenerationConfig config;
    std::cout << "Topology (1 = random, 2 = grid, 3 = tree): ";
    const int topology = ReadIntInRange(1, 3);
    if (topology == 2)
        config.topology = GraphTopology::Grid;
    else if (topology == 3)
        config.topology = GraphTopology::Tree;

    config.kind = ReadGraphKind();
    std::cout << "Vertex count: ";
    config.vertices = ReadIntInRange(0, std::numeric_limits<int>::max());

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
    config.min_weight = ReadNonnegativeDouble();
    std::cout << "Maximum weight (at least " << config.min_weight << "): ";
    config.max_weight = ReadNonnegativeDouble();
    while (config.max_weight < config.min_weight)
    {
        std::cout << "Maximum weight must be at least " << config.min_weight << ": ";
        config.max_weight = ReadNonnegativeDouble();
    }

    std::cout << "Seed (nonnegative integer): ";
    config.seed = ReadUInt64();
    auto generated = generate_graph(config);
    switch (generated.status) {
        case GenerationStatus::Success: break;
        case GenerationStatus::InvalidVertexCount:
            std::cout << "Invalid vertex count.\n";
            return nullptr;
        case GenerationStatus::InvalidWeights:
            std::cout << "Invalid weight range.\n";
            return nullptr;
        case GenerationStatus::InvalidEdgeCount:
            std::cout << "Invalid edge count.\n";
            return nullptr;
        case GenerationStatus::InvalidColumns:
            std::cout << "Invalid grid width.\n";
            return nullptr;
        case GenerationStatus::TooManyEdges:
            std::cout << "Too many edges for this graph.\n";
            return nullptr;
    }
    std::cout << "Generated " << generated.graph->vertex_count() << " vertices and " << generated.graph->edge_count()
              << " edges with seed " << config.seed << ".\n";
    return std::move(generated.graph);
}

int ReadVertex(const ConsoleGraph& graph, const char* prompt, bool allow_all = false)
{
    if (graph.vertex_count() == 0)
        throw std::invalid_argument("Add a vertex or create a nonempty graph first.");

    std::cout << prompt << (allow_all ? " ID (-1 = show all distances): " : " ID: ");
    while (true)
    {
        const int id = ReadInt();
        if (graph.has_vertex(id) || (allow_all && id == -1))
            return id;
        std::cout << "Vertex " << id << " was not found. Enter a vertex ID: ";
    }
}

void ShowGraph(const ConsoleGraph& graph)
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

void AddEdge(ConsoleGraph& graph)
{
    const int from = ReadVertex(graph, "Start vertex");
    const int to = ReadVertex(graph, "End vertex");
    std::cout << "Weight: ";
    const auto result = graph.add_edge(from, to, ReadNonnegativeDouble());
    if (result.status != EdgeEditStatus::Success) {
        std::cout << (result.status == EdgeEditStatus::InvalidWeight ? "Invalid weight.\n" : "Vertex not found.\n");
        return;
    }
    std::cout << "Added edge #" << result.id << ".\n";
}

void RemoveEdge(ConsoleGraph& graph)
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

void ChangeWeight(ConsoleGraph& graph)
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
    if (graph.set_edge_weight(id, ReadNonnegativeDouble()) != EdgeEditStatus::Success) {
        std::cout << "Could not update edge weight.\n";
        return;
    }
    std::cout << "Updated edge #" << id << ".\n";
}

void PrintDistance(const ShortestPaths<double>& paths, int target)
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

void FindShortestPaths(const ConsoleGraph& graph)
{
    const int source = ReadVertex(graph, "Start vertex");
    const int target = ReadVertex(graph, "Target vertex", true);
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

void ColorGraph(const ConsoleGraph& graph)
{
    const auto* undirected = dynamic_cast<const UndirectedGraph<double>*>(&graph);
    if (!undirected) {
        std::cout << "Coloring requires an undirected graph.\n";
        return;
    }
    const auto coloring = greedy_color(*undirected);
    if (coloring.status == ColoringStatus::SelfLoop) {
        std::cout << "A graph with a self-loop cannot be properly colored.\n";
        return;
    }
    std::cout << "Colors used: " << coloring.color_count << '\n';
    for (int index = 0; index < graph.vertex_count(); ++index)
    {
        const int id = graph.vertex_at(index).id;
        std::cout << "Vertex " << id << ": color " << coloring.color(id) << '\n';
    }
}

} // Безымянное пространство имён

void RunConsoleMenu()
{
    auto graph = make_graph<double>(0, GraphKind::Directed);
    campus::CampusMap campus_map;
    std::cout << std::setprecision(std::numeric_limits<double>::digits10);
    while (true)
    {
        PrintMenu(*graph);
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
                    ShowGraph(*graph);
                    break;
                case 3:
                {
                    const int vertex = graph->add_vertex();
                    std::cout << "Added vertex " << vertex << ".\n";
                    break;
                }
                case 4:
                {
                    const int vertex = ReadVertex(*graph, "Vertex to remove");
                    graph->remove_vertex(vertex);
                    std::cout << "Removed vertex " << vertex << " and its incident edges.\n";
                    break;
                }
                case 5:
                    AddEdge(*graph);
                    break;
                case 6:
                    RemoveEdge(*graph);
                    break;
                case 7:
                    ChangeWeight(*graph);
                    break;
                case 8:
                    FindShortestPaths(*graph);
                    break;
                case 9:
                    RunCampusMenu(campus_map);
                    break;
                case 10:
                    if (auto generated = ReadGeneratedGraph())
                        graph = std::move(generated);
                    break;
                case 11:
                    ColorGraph(*graph);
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
