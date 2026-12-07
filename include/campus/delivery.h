#pragma once

#include <stdexcept>

#include "algorithms/dijkstra.h"

namespace campus {

enum PlaceId { DispatchA, DispatchB, Passage, Library, BuildingB, Workshop, PlaceCount };
enum class PlaceKind { Dispatch, Junction, Destination };

struct Place {
    const char* name;
    PlaceKind kind;
};

inline constexpr Place places[PlaceCount] = {
    {"Dispatch A", PlaceKind::Dispatch},
    {"Dispatch B", PlaceKind::Dispatch},
    {"Central Passage", PlaceKind::Junction},
    {"Library", PlaceKind::Junction},
    {"Building B", PlaceKind::Destination},
    {"Workshop", PlaceKind::Destination}
};

inline bool is_destination(int vertex)
{
    return vertex >= 0 && vertex < PlaceCount && places[vertex].kind == PlaceKind::Destination;
}

enum class DeliveryStatus { Ready, NoRoute, InvalidDestination };

struct DeliveryPlan {
    DeliveryStatus status = DeliveryStatus::NoRoute;
    int dispatch = -1;
    int minutes = 0;
    DynamicArray<int> route{0};

    bool has_route() const { return status == DeliveryStatus::Ready; }
    bool meets_deadline(int deadline) const { return has_route() && minutes <= deadline; }
};

class CampusMap {
public:
    const Graph<int>& graph() const { return graph_; }

    bool close_passage(int id) { return graph_.remove_edge(id); }
    void reset() { graph_ = make_demo_graph(); }

    DeliveryPlan plan_delivery(int destination, DijkstraMethod method) const
    {
        if (!is_destination(destination))
            return {DeliveryStatus::InvalidDestination};

        // В графе с обратным направлением рёбер считаем расстояния от пункта назначения.
        // В исходном графе это время доставки из каждой точки отправления до пункта назначения.
        Graph<int> reversed(PlaceCount, GraphKind::Directed);
        const auto& edges = graph_.edges();
        for (int i = 0; i < edges.get_size(); ++i)
        {
            const auto& edge = edges.get(i);
            add_passage(reversed, edge.to, edge.from, edge.weight);
        }
        const auto paths = dijkstra(reversed, destination, method);

        int best_dispatch = -1;
        int best_minutes = 0;
        for (int vertex = 0; vertex < PlaceCount; ++vertex)
        {
            if (places[vertex].kind != PlaceKind::Dispatch)
                continue;

            const auto distance = paths.distance(vertex);
            if (distance.status != PathStatus::Finite)
                continue;
            const int minutes = distance.value;
            if (best_dispatch == -1 || minutes < best_minutes)
            {
                best_dispatch = vertex;
                best_minutes = minutes;
            }
        }
        if (best_dispatch == -1)
            return {};

        const auto reverse_route = paths.path_to(best_dispatch);
        const int length = reverse_route.value.get_size();
        DynamicArray<int> route(length);
        for (int i = 0; i < length; ++i)
            route.set(reverse_route.value.get(length - 1 - i), i);

        return {DeliveryStatus::Ready, best_dispatch, best_minutes, route};
    }

private:
    static void add_passage(Graph<int>& graph, int from, int to, int minutes)
    {
        if (graph.add_edge(from, to, minutes).status != EdgeEditStatus::Success)
            throw std::logic_error("Invalid passage in campus map");
    }

    static Graph<int> make_demo_graph()
    {
        Graph<int> graph(PlaceCount, GraphKind::Directed);
        add_passage(graph, DispatchA, Passage, 3);
        add_passage(graph, Passage, BuildingB, 4);
        add_passage(graph, DispatchB, Library, 5);
        add_passage(graph, Library, BuildingB, 5);
        // Проход открыт в обе стороны. Каждому направлению соответствует отдельный идентификатор ребра.
        add_passage(graph, Library, Workshop, 3);
        add_passage(graph, Workshop, Library, 3);
        add_passage(graph, Passage, Workshop, 8);
        return graph;
    }

    Graph<int> graph_ = make_demo_graph();
};

} // Пространство имён campus
