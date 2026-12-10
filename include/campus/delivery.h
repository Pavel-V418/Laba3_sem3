#pragma once

#include <stdexcept>

#include "algorithms/dijkstra.h"

namespace campus {

// Места кампуса. Номер места совпадает с ID вершины графа.
enum PlaceId {
    DispatchA, DispatchB, DispatchC,                        // пункты отправки
    Passage, Parking, Library, Square, Bridge, Alley,       // перекрёстки
    BuildingB, Workshop, Canteen, Dormitory, SportsHall,    // получатели
    PlaceCount
};
enum class PlaceKind { Dispatch, Junction, Destination };

struct Place {
    const char* name;
    PlaceKind kind;
};

inline constexpr Place places[PlaceCount] = {
    {"Dispatch A", PlaceKind::Dispatch},
    {"Dispatch B", PlaceKind::Dispatch},
    {"Dispatch C", PlaceKind::Dispatch},
    {"Central Passage", PlaceKind::Junction},
    {"Parking", PlaceKind::Junction},
    {"Library", PlaceKind::Junction},
    {"Main Square", PlaceKind::Junction},
    {"Bridge", PlaceKind::Junction},
    {"Alley", PlaceKind::Junction},
    {"Building B", PlaceKind::Destination},
    {"Workshop", PlaceKind::Destination},
    {"Canteen", PlaceKind::Destination},
    {"Dormitory", PlaceKind::Destination},
    {"Sports Hall", PlaceKind::Destination}
};

inline bool is_destination(int vertex)
{
    return vertex >= 0 && vertex < PlaceCount && places[vertex].kind == PlaceKind::Destination;
}

enum class DeliveryStatus { Ready, NoRoute, InvalidDestination };

struct DeliveryPlan {
    DeliveryStatus status = DeliveryStatus::NoRoute;
    int dispatch = -1; // откуда везём: выбранный пункт отправки или начало маршрута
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
        DirectedGraph<int> reversed(PlaceCount);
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

    // Маршрут между двумя любыми местами: обычный запуск Дейкстры от начала маршрута.
    DeliveryPlan plan_route(int from, int to, DijkstraMethod method) const
    {
        if (from < 0 || from >= PlaceCount || to < 0 || to >= PlaceCount)
            return {DeliveryStatus::InvalidDestination};

        const auto paths = dijkstra(graph_, from, method);
        const auto distance = paths.distance(to);
        if (distance.status != PathStatus::Finite)
            return {};
        return {DeliveryStatus::Ready, from, distance.value, paths.path_to(to).value};
    }

private:
    static void add_passage(Graph<int>& graph, int from, int to, int minutes)
    {
        if (graph.add_edge(from, to, minutes).status != EdgeEditStatus::Success)
            throw std::logic_error("Invalid passage in campus map");
    }

    // Два направления одного прохода — два отдельных ребра (у каждого свой ID, его можно закрыть отдельно).
    static void add_two_way(Graph<int>& graph, int first, int second, int minutes)
    {
        add_passage(graph, first, second, minutes);
        add_passage(graph, second, first, minutes);
    }

    // ID рёбер выдаются по порядку добавления, начиная с 1.
    static DirectedGraph<int> make_demo_graph()
    {
        DirectedGraph<int> graph(PlaceCount);
        add_passage(graph, DispatchA, Passage, 3);    // #1
        add_passage(graph, Passage, BuildingB, 4);    // #2
        add_passage(graph, DispatchA, Parking, 2);    // #3
        add_two_way(graph, Parking, Workshop, 3);     // #4, #5
        add_passage(graph, Passage, Workshop, 6);     // #6
        add_two_way(graph, Workshop, Library, 3);     // #7, #8
        add_passage(graph, Library, Square, 4);       // #9
        add_passage(graph, Passage, Square, 6);       // #10
        add_passage(graph, Square, BuildingB, 3);     // #11
        add_passage(graph, DispatchB, Library, 5);    // #12
        add_passage(graph, DispatchB, Bridge, 4);     // #13
        add_two_way(graph, Bridge, Square, 4);        // #14, #15
        add_passage(graph, Bridge, SportsHall, 3);    // #16
        add_passage(graph, Bridge, Canteen, 5);       // #17
        add_passage(graph, Square, Canteen, 4);       // #18
        add_two_way(graph, Canteen, Alley, 2);        // #19, #20
        add_passage(graph, BuildingB, Alley, 3);      // #21
        add_passage(graph, DispatchC, Alley, 4);      // #22
        add_passage(graph, DispatchC, Dormitory, 6);  // #23
        add_passage(graph, Alley, Dormitory, 3);      // #24
        add_two_way(graph, Dormitory, SportsHall, 4); // #25, #26
        add_passage(graph, Canteen, Dormitory, 3);    // #27
        return graph;
    }

    DirectedGraph<int> graph_ = make_demo_graph();
};

} // Пространство имён campus
