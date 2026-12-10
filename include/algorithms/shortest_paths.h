#pragma once

// Результат поиска кратчайших путей: расстояния, статусы и восстановление путей по ID вершин.
// Здесь реализован ответ алгоритма Дейкстры

#include "graph/graph.h"

enum class PathStatus { // что мы знаем о пути до этой вершины
    Unreachable, // пути от источника нет. Это стартовое значение у всех вершин
    Finite, // путь найден, расстояние в distance правильное
    Overflow, // путь есть, но длина не помещается в тип Weight
    UnknownVertex, // спросили про ID, которого нет в графе
    UnknownSource // объект результата пустой, т.е. Дейкстру не запускали или источник не нашёлся
};

template<class T>
struct PathResult { // обёртка для ответов
    PathStatus status;
    T value;
};

namespace dijkstra_detail { // предварительное объявление (чтобы записать в friend)
template<class Weight, class T> class Search;
}

template<class Weight>
class ShortestPaths {
public:
    ShortestPaths() : paths_(0) {}
    bool has_source() const { return vertex_count() > 0; } // есть ли результат
    int vertex_count() const { return paths_.get_size(); } // кол-во вершин в результате
    int vertex_id(int index) const { return paths_.get(index).id; }

    PathStatus status(int vertex) const {
        const int index = vertex_index(vertex); // id-> позиция в массиве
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

    PathResult<DynamicArray<int>> path_to(int vertex) const { // возвращает кратчайший путь от источника до вершины
        const int position = vertex_index(vertex);
        if (position < 0)
            return {has_source() ? PathStatus::UnknownVertex : PathStatus::UnknownSource, DynamicArray<int>(0)};
        const auto state = paths_.get(position).status;
        if (state != PathStatus::Finite) // восстанавливать нечего
            return {state, DynamicArray<int>(0)};

        int length = 0;
        for (int current = position; current != -1; current = paths_.get(current).parent) // пока не дошли до источника (у него нет родителя)
            ++length;

        PathResult<DynamicArray<int>> result{PathStatus::Finite, DynamicArray<int>(length)};
        int current = position;
        for (int index = length - 1; index >= 0; --index) { // от низа к началу
            const auto& step = paths_.get(current); // ссылка на запись текущей вершины
            result.value.set(step.id, index); // кладём её id
            current = step.parent;
        }
        return result;
    }

private:
    template<class W, class T> friend class dijkstra_detail::Search; // Search должен писать в приватный paths_

    struct Path {
        int id = -1;
        PathStatus status = PathStatus::Unreachable;
        Weight distance{};
        int parent = -1;
    };

    template<class T>
    explicit ShortestPaths(const Graph<Weight, T>& graph) : paths_(graph.vertex_count()) { // загатовка результата под дейкстру
        for (int index = 0; index < vertex_count(); ++index)
            paths_.get(index).id = graph.vertex_at(index).id;
    }

    int vertex_index(int id) const {
        return graph_detail::find_id_index(vertex_count(), id, [this](int position) {
            return vertex_id(position);
        });
    }

    DynamicArray<Path> paths_; // массив записей вершин
};
