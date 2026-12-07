#pragma once

#include "algorithms/dijkstra_detail.h"
#include "algorithms/indexed_min_heap.h"

template<class Weight, class T>
ShortestPaths<Weight> dijkstra_heap(const Graph<Weight, T>& graph, int source) {
    const auto source_position = graph.vertex_index(source);
    if (!source_position.has_value())
        return {};
    const int source_index = source_position.get_value();
    dijkstra_detail::Search<Weight, T> search(graph, source_index);
    dijkstra_detail::IndexedMinHeap<Weight> pending(graph.vertex_count());
    pending.push(source_index, Weight{});

    while (!pending.empty()) {
        const int nearest = pending.pop_min();
        graph.for_each_outgoing_at(nearest, [&](const Edge<Weight>& edge) {
            const int to = graph.vertex_index(edge.to).get_value();
            // При неотрицательных весах расстояние до извлечённой из кучи вершины уже окончательное.
            if (!search.relax(nearest, to, edge.weight))
                return;

            const Weight distance = search.distance(to);
            if (pending.contains(to))
                pending.decrease_key(to, distance);
            else
                pending.push(to, distance);
        });
    }
    return search.finish();
}
