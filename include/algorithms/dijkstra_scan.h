#pragma once

#include "algorithms/dijkstra_detail.h"

template<class Weight, class T>
ShortestPaths<Weight> dijkstra_scan(const Graph<Weight, T>& graph, int source) {
    const auto source_position = graph.vertex_index(source);
    if (!source_position.has_value())
        return {};
    dijkstra_detail::Search<Weight, T> search(graph, source_position.get_value());
    const int size = graph.vertex_count();
    DynamicArray<bool> settled(size);
    for (int vertex = 0; vertex < size; ++vertex)
        settled.set(false, vertex);

    while (true) {
        int nearest = -1;
        for (int vertex = 0; vertex < size; ++vertex) {
            if (settled.get(vertex) || search.status(vertex) != PathStatus::Finite)
                continue;
            if (nearest == -1 || search.distance(vertex) < search.distance(nearest))
                nearest = vertex;
        }
        if (nearest == -1)
            break;
        settled.set(true, nearest);

        graph.for_each_outgoing_at(nearest, [&](const Edge<Weight>& edge) {
            search.relax(nearest, graph.vertex_index(edge.to).get_value(), edge.weight);
        });
    }
    return search.finish();
}
