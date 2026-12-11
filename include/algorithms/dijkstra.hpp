#pragma once

// Алгоритм Дейкстры в двух вариантах с общим ядром Search:

#include <cmath>
#include <limits>
#include <type_traits>

#include "algorithms/indexed_min_heap.hpp"
#include "algorithms/shortest_paths.hpp"

namespace dijkstra_detail {

template<class Weight, class T>
class Search { // объект одного запуска Дейкстры
public:
    Search(const Graph<Weight, T>& graph, int source_index); // вершина, с которой начинается поиск

    // что сейчас известно про вершину
    PathStatus status(int index) const;
    Weight distance(int index) const;

    // можно ли улучшить путь до to, если идти через from
    bool relax(int from, int to, Weight weight);

    ShortestPaths<Weight> finish();

private:
    static bool try_add(Weight current, Weight weight, Weight& sum);

    // пометить вершины за overflow, как overflow (чтобы если мы не обработали вершину, то это не потому что пути нет,
    // а из-за переполнения)
    void mark_overflow_paths();

    const Graph<Weight, T>& graph_; // исходный граф
    ShortestPaths<Weight> result_;
};

} // dijkstra_detail

// ---------- Наблюдатель за ходом алгоритма ----------
// Наблюдатель по умолчанию ничего не делает
struct NoDijkstraObserver {
    template<class Weight>
    void settle(int, const Weight&) {}

    template<class Weight>
    void relax(int, int, bool, const Weight&) {}

    void scanned(int) {}

    template<class Weight>
    void heap_push(int, const Weight&) {}

    template<class Weight>
    void heap_decrease(int, const Weight&) {}

    void heap_pop(int) {}
};

// ---------- Варианты дейкстры ----------

template<class Weight, class T> // O(V^2)
ShortestPaths<Weight> dijkstra_scan(const Graph<Weight, T>& graph, int source);

template<class Weight, class T, class Observer> // то же, но с наблюдателем
ShortestPaths<Weight> dijkstra_scan(const Graph<Weight, T>& graph, int source, Observer& observer);

// ---------- Двоичная куча ----------

template<class Weight, class T>
ShortestPaths<Weight> dijkstra_heap(const Graph<Weight, T>& graph, int source);

template<class Weight, class T, class Observer>
ShortestPaths<Weight> dijkstra_heap(const Graph<Weight, T>& graph, int source, Observer& observer);

// ---------- Выбор варианта ----------

enum class DijkstraMethod {
    Scan,
    Heap
};

template<class Weight, class T>
ShortestPaths<Weight> dijkstra(const Graph<Weight, T>& graph, int source, DijkstraMethod method);

template<class Weight, class T, class Observer>
ShortestPaths<Weight> dijkstra(const Graph<Weight, T>& graph, int source, DijkstraMethod method, Observer& observer);

#include "dijkstra.tpp"
