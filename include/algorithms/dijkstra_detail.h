#pragma once

#include "graph/graph.h"

enum class PathStatus { Unreachable, Finite, Overflow, UnknownVertex, UnknownSource };

template<class T>
struct PathResult {
    PathStatus status;
    T value;
};

namespace dijkstra_detail {
template<class Weight, class T> class Search;
}

template<class Weight>
class ShortestPaths {
public:
    ShortestPaths() : paths_(0) {}
    bool has_source() const { return vertex_count() > 0; }
    int vertex_count() const { return paths_.get_size(); }
    int vertex_id(int index) const { return paths_.get(index).id; }
    PathStatus status(int vertex) const {
        const int index = vertex_index(vertex);
        if (!has_source())
            return PathStatus::UnknownSource;
        return index < 0 ? PathStatus::UnknownVertex : paths_.get(index).status;
    }

    PathResult<Weight> distance(int vertex) const {
        const int index = vertex_index(vertex);
        if (index < 0)
            return {has_source() ? PathStatus::UnknownVertex : PathStatus::UnknownSource, Weight{}};
        const auto& path = paths_.get(index);
        return {path.status, path.distance};
    }

    PathResult<DynamicArray<int>> path_to(int vertex) const {
        const int position = vertex_index(vertex);
        if (position < 0)
            return {has_source() ? PathStatus::UnknownVertex : PathStatus::UnknownSource, DynamicArray<int>(0)};
        const auto state = paths_.get(position).status;
        if (state != PathStatus::Finite)
            return {state, DynamicArray<int>(0)};

        int length = 0;
        for (int current = position; current != -1; current = paths_.get(current).parent)
            ++length;

        PathResult<DynamicArray<int>> result{PathStatus::Finite, DynamicArray<int>(length)};
        int current = position;
        for (int index = length - 1; index >= 0; --index) {
            const auto& step = paths_.get(current);
            result.value.set(step.id, index);
            current = step.parent;
        }
        return result;
    }

private:
    template<class W, class T> friend class dijkstra_detail::Search;

    struct Path {
        int id = -1;
        PathStatus status = PathStatus::Unreachable;
        Weight distance{};
        int parent = -1;
    };

    template<class T>
    explicit ShortestPaths(const Graph<Weight, T>& graph) : paths_(graph.vertex_count()) {
        for (int index = 0; index < vertex_count(); ++index)
            paths_.get(index).id = graph.vertex_at(index).id;
    }

    int vertex_index(int id) const {
        return graph_detail::find_id_index(vertex_count(), id, [this](int position) {
            return vertex_id(position);
        });
    }

    DynamicArray<Path> paths_;
};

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
                const int to = graph_.vertex_index(edge.to).get_value();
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
