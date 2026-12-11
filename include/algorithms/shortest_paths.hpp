#pragma once

// Результат поиска кратчайших путей: расстояния, статусы и восстановление путей по ID вершин.
// Здесь реализован ответ алгоритма Дейкстры

#include "graph/graph.hpp"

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
    ShortestPaths();
    bool has_source() const; // есть ли результат
    int vertex_count() const; // кол-во вершин в результате
    int vertex_id(int index) const;

    PathStatus status(int vertex) const;

    PathResult<Weight> distance(int vertex) const;

    PathResult<DynamicArray<int>> path_to(int vertex) const; // возвращает кратчайший путь от источника до вершины

private:
    template<class W, class T> friend class dijkstra_detail::Search; // Search должен писать в приватный paths_

    struct Path {
        int id = -1;
        PathStatus status = PathStatus::Unreachable;
        Weight distance{};
        int parent = -1;
    };

    template<class T>
    explicit ShortestPaths(const Graph<Weight, T>& graph); // загатовка результата под дейкстру

    int vertex_index(int id) const;

    DynamicArray<Path> paths_; // массив записей вершин
};

#include "shortest_paths.tpp"
