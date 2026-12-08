#pragma once

// Алгоритм Дейкстры в двух вариантах с общим ядром Search:
//  - dijkstra_scan: выбор ближайшей вершины перебором, O(V^2 + E);
//  - dijkstra_heap: выбор через индексированную кучу, O((V + E) log V).
// dijkstra(graph, source, method) выбирает вариант во время выполнения.

#include <cmath>
#include <limits>
#include <type_traits>

#include "algorithms/indexed_min_heap.h"
#include "algorithms/shortest_paths.h"

namespace dijkstra_detail {

template<class Weight, class T>
class Search {
public:
    Search(const Graph<Weight, T>& graph, int source_index)
        : graph_(graph), result_(graph) {
        result_.paths_.get(source_index).status = PathStatus::Finite;
    }

    // Внутри поиска и кучи вершины обозначаются позициями в массиве. Результат доступен по идентификаторам вершин.
    PathStatus status(int index) const { return result_.paths_.get(index).status; }
    Weight distance(int index) const { return result_.paths_.get(index).distance; }

    bool relax(int from, int to, Weight weight) {
        const Weight current = result_.paths_.get(from).distance;
        auto& next = result_.paths_.get(to);
        Weight candidate{};
        if (!try_add(current, weight, candidate)) {
            if (next.status == PathStatus::Unreachable)
                next.status = PathStatus::Overflow;
            return false;
        }
        if (next.status == PathStatus::Finite && candidate >= next.distance)
            return false;
        next.status = PathStatus::Finite;
        next.distance = candidate;
        next.parent = from;
        return true;
    }

    ShortestPaths<Weight> finish() {
        mark_overflow_paths();
        return result_;
    }

private:
    static bool try_add(Weight current, Weight weight, Weight& sum) {
        if constexpr (std::is_integral_v<Weight>) {
            if (weight > std::numeric_limits<Weight>::max() - current)
                return false;
            sum = current + weight;
            return true;
        } else {
            sum = current + weight;
            return std::isfinite(sum);
        }
    }

    // Распространяем признак переполнения после обработки конечных расстояний.
    // Если расстояние до вершины переполнилось, любой путь через неё тоже выходит за пределы типа веса.
    void mark_overflow_paths() {
        DynamicArray<int> queue(0);
        for (int vertex = 0; vertex < graph_.vertex_count(); ++vertex) {
            if (status(vertex) == PathStatus::Overflow) {
                queue.resize(graph_.vertex_count());
                break;
            }
        }
        if (queue.get_size() == 0)
            return;

        int end = 0;
        for (int vertex = 0; vertex < graph_.vertex_count(); ++vertex) {
            if (status(vertex) == PathStatus::Overflow)
                queue.set(vertex, end++);
        }
        for (int head = 0; head < end; ++head) {
            graph_.for_each_outgoing_at(queue.get(head), [&](const Edge<Weight>& edge) {
                const int to = graph_detail::target_index(graph_, edge);
                auto& next = result_.paths_.get(to);
                if (next.status == PathStatus::Unreachable) {
                    next.status = PathStatus::Overflow;
                    queue.set(to, end++);
                }
            });
        }
    }

    const Graph<Weight, T>& graph_;
    ShortestPaths<Weight> result_;
};

} // Пространство имён dijkstra_detail

// ---------- Перебор ----------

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
            search.relax(nearest, graph_detail::target_index(graph, edge), edge.weight);
        });
    }
    return search.finish();
}

// ---------- Двоичная куча ----------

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
            const int to = graph_detail::target_index(graph, edge);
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

// ---------- Выбор варианта ----------

enum class DijkstraMethod { Scan, Heap };

template<class Weight, class T>
ShortestPaths<Weight> dijkstra(const Graph<Weight, T>& graph, int source, DijkstraMethod method)
{
    return method == DijkstraMethod::Scan
        ? dijkstra_scan(graph, source)
        : dijkstra_heap(graph, source);
}
