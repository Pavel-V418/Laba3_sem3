// Реализация логики доставки. Подключается в конце delivery.hpp.
// Классы здесь не шаблонные, поэтому функции помечены inline (файл подключается во многие единицы трансляции).

namespace campus {

inline bool is_destination(int vertex){
    return vertex >= 0 && vertex < PlaceCount && places[vertex].kind == PlaceKind::Destination;
}

inline bool DeliveryPlan::has_route() const { return status == DeliveryStatus::Ready; }

inline bool DeliveryPlan::meets_deadline(int deadline) const { return has_route() && minutes <= deadline; }

inline const Graph<int>& CampusMap::graph() const { return graph_; }

inline bool CampusMap::close_passage(int id) { return graph_.remove_edge(id); }

inline void CampusMap::reset() { graph_ = make_demo_graph(); }

inline DeliveryPlan CampusMap::plan_delivery(int destination, DijkstraMethod method) const{
    NoDijkstraObserver nobody;
    return plan_delivery(destination, method, nobody);
}

inline DeliveryPlan CampusMap::plan_route(int from, int to, DijkstraMethod method) const{
    NoDijkstraObserver nobody;
    return plan_route(from, to, method, nobody);
}

// Методы с наблюдателем - шаблоны, поэтому без inline
template<class Observer>
DeliveryPlan CampusMap::plan_delivery(int destination, DijkstraMethod method, Observer& observer) const{
    if (!is_destination(destination))
        return {DeliveryStatus::InvalidDestination};

    // В графе с обратным направлением рёбер считаем расстояния от пункта назначения.
    // В исходном графе это время доставки из каждой точки отправления до пункта назначения.
    DirectedGraph<int> reversed(PlaceCount);
    const auto& edges = graph_.edges();
    for (int i = 0; i < edges.get_size(); ++i){
        const auto& edge = edges.get(i);
        add_passage(reversed, edge.to, edge.from, edge.weight);
    }
    const auto paths = dijkstra(reversed, destination, method, observer);

    int best_dispatch = -1;
    int best_minutes = 0;
    for (int vertex = 0; vertex < PlaceCount; ++vertex){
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

template<class Observer>
DeliveryPlan CampusMap::plan_route(int from, int to, DijkstraMethod method, Observer& observer) const{
    if (from < 0 || from >= PlaceCount || to < 0 || to >= PlaceCount)
        return {DeliveryStatus::InvalidDestination};

    const auto paths = dijkstra(graph_, from, method, observer);
    const auto distance = paths.distance(to);
    if (distance.status != PathStatus::Finite)
        return {};
    return {DeliveryStatus::Ready, from, distance.value, paths.path_to(to).value};
}

inline void CampusMap::add_passage(Graph<int>& graph, int from, int to, int minutes){
    if (graph.add_edge(from, to, minutes).status != EdgeEditStatus::Success)
        throw std::logic_error("Invalid passage in campus map");
}

inline void CampusMap::add_two_way(Graph<int>& graph, int first, int second, int minutes){
    add_passage(graph, first, second, minutes);
    add_passage(graph, second, first, minutes);
}

inline DirectedGraph<int> CampusMap::make_demo_graph(){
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

} // Пространство имён campus
