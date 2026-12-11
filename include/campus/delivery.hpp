#pragma once

#include <stdexcept>

#include "algorithms/dijkstra.hpp"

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

inline bool is_destination(int vertex);

enum class DeliveryStatus { Ready, NoRoute, InvalidDestination };

struct DeliveryPlan {
    DeliveryStatus status = DeliveryStatus::NoRoute;
    int dispatch = -1; // откуда везём: выбранный пункт отправки или начало маршрута
    int minutes = 0;
    DynamicArray<int> route{0};

    bool has_route() const;
    bool meets_deadline(int deadline) const;
};

class CampusMap {
public:
    const Graph<int>& graph() const;

    bool close_passage(int id);
    void reset();

    DeliveryPlan plan_delivery(int destination, DijkstraMethod method) const; // ближайший путь отправки до кампуса

    // Маршрут между двумя любыми местами: обычный запуск Дейкстры от начала маршрута.
    DeliveryPlan plan_route(int from, int to, DijkstraMethod method) const; // маршрут между любыми местами

    // То же, но шаги Дейкстры сообщаются наблюдателю (для пошагового показа в окне)
    template<class Observer>
    DeliveryPlan plan_delivery(int destination, DijkstraMethod method, Observer& observer) const;

    template<class Observer>
    DeliveryPlan plan_route(int from, int to, DijkstraMethod method, Observer& observer) const;

private:
    static void add_passage(Graph<int>& graph, int from, int to, int minutes); // добавить направление

    // Два направления одного прохода — два отдельных ребра (у каждого свой ID, его можно закрыть отдельно).
    static void add_two_way(Graph<int>& graph, int first, int second, int minutes);

    // ID рёбер выдаются по порядку добавления, начиная с 1.
    static DirectedGraph<int> make_demo_graph();

    DirectedGraph<int> graph_ = make_demo_graph();
};

} // Пространство имён campus

#include "delivery.tpp"
