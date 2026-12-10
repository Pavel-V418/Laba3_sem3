#pragma once

// Алгоритм Дейкстры в двух вариантах с общим ядром Search:

#include <cmath>
#include <limits>
#include <type_traits>

#include "algorithms/indexed_min_heap.h"
#include "algorithms/shortest_paths.h"

namespace dijkstra_detail {

template<class Weight, class T>
class Search { // объект одного запуска Дейкстры
public:
    Search(const Graph<Weight, T>& graph, int source_index) // вершина, с которой начинается поиск
        : graph_(graph), result_(graph) {
        result_.paths_.get(source_index).status = PathStatus::Finite; // меняем статус стаортовой вершины
    }

    // что сейчас известно про вершину
    PathStatus status(int index) const { return result_.paths_.get(index).status; }
    Weight distance(int index) const { return result_.paths_.get(index).distance; }

    // можно ли улучшить путь до to, если идти через from
    bool relax(int from, int to, Weight weight) {
        const Weight current = result_.paths_.get(from).distance; // расст от старта до from
        auto& next = result_.paths_.get(to); // сл верш
        Weight candidate{}; // перем. для предполагаемого расст от старта до to через from
        if (!try_add(current, weight, candidate)) {
            // м.б. путь до сл вершины (Finite), а просто путь через from слишком большой
            // надо сохр. прошлый путь
            if (next.status == PathStatus::Unreachable) // пути ещё не было
                next.status = PathStatus::Overflow;
            return false;
        }
        if (next.status == PathStatus::Finite && candidate >= next.distance) // если уже был конеч. рез и предложенный путь длиннее
            return false; // оставляем путь как есть
        // перезаписываем на новый путь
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
        if constexpr (std::is_integral_v<Weight>) { // явл ли целочисленным (компилятор выбирает ветку сразу)
            if (weight > std::numeric_limits<Weight>::max() - current)
                return false;
            sum = current + weight;
            return true;
        } else {
            sum = current + weight;
            return std::isfinite(sum);
        }
    }

    // пометить вершины за overflow, как overflow (чтобы если мы не обработали вершину, то это не потому что пути нет,
    // а из-за переполнения)
    void mark_overflow_paths() {
        DynamicArray<int> queue(0); // Очередь для обхода в ширину
        for (int vertex = 0; vertex < graph_.vertex_count(); ++vertex) {
            if (status(vertex) == PathStatus::Overflow) {
                queue.resize(graph_.vertex_count());
                break;
            }
        } // есть ли хоть 1 overflow
        if (queue.get_size() == 0)
            return;

        int end = 0; // конец очереди (куда писать)
        for (int vertex = 0; vertex < graph_.vertex_count(); ++vertex) {
            if (status(vertex) == PathStatus::Overflow)
                queue.set(vertex, end++);
        } // кладём в очередь все стартовые overflow вершины

        for (int head = 0; head < end; ++head) { // head - откуда читаем, end - куда пишем (может расти прямо во время цикла)
            // берёт вершину из очереди и перебирает все исходящие из неё рёбра
            graph_.for_each_outgoing_at(queue.get(head), [&](const Edge<Weight>& edge) {
                const int to = graph_detail::target_index(graph_, edge); // конец ребра
                auto& next = result_.paths_.get(to); // сслыка на запись в результате

                if (next.status == PathStatus::Unreachable) {
                    next.status = PathStatus::Overflow;
                    queue.set(to, end++); // кладём в очередь новую overflow верш, чтобы обработать все за ней
                }
            });
        }
    }

    const Graph<Weight, T>& graph_; // исходный граф
    ShortestPaths<Weight> result_;
};

} // dijkstra_detail

// ---------- Варианты дейкстры ----------

template<class Weight, class T> // O(V^2)
ShortestPaths<Weight> dijkstra_scan(const Graph<Weight, T>& graph, int source) {
    const auto source_position = graph.vertex_index(source);
    if (!source_position.has_value())
        return {};

    dijkstra_detail::Search<Weight, T> search(graph, source_position.get_value()); // создали объект поиска

    const int size = graph.vertex_count();
    DynamicArray<bool> settled(size); // массив галочек "эта вершина готова" (если true - расст этой верш окончательное)

    for (int vertex = 0; vertex < size; ++vertex)
        settled.set(false, vertex);

    while (true) { // просматриваем все вершины и ищем незакрытые
        int nearest = -1; // индекс лучше кандидата
        for (int vertex = 0; vertex < size; ++vertex) {
            if (settled.get(vertex) || search.status(vertex) != PathStatus::Finite) // готовые или без норм пути - скип
                continue;
            if (nearest == -1 || search.distance(vertex) < search.distance(nearest)) // никого нет или тек расст лучшее, чем у ранее найденной
                nearest = vertex;
        }
        if (nearest == -1) // все достижимые уже закрыты
            break;
        settled.set(true, nearest); // Закрываем ближайшую: её расстояние окончательное

        // для каждого исходящего ребра лучшей вершины пробуем улучшить путь
        graph.for_each_outgoing_at(nearest, [&](const Edge<Weight>& edge) {
            // результат relax не нужен, тк следующую ближайшую мы всё равно найдём перебором на следующем круге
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
    dijkstra_detail::IndexedMinHeap<Weight> pending(graph.vertex_count()); // пустая куча
    pending.push(source_index, Weight{});

    while (!pending.empty()) {
        const int nearest = pending.pop_min(); // достаём ближайшую из кучи (= поставили галочку)
        graph.for_each_outgoing_at(nearest, [&](const Edge<Weight>& edge) { // перебираем все рёбра вершины
            const int to = graph_detail::target_index(graph, edge); // индекс верш на другом конце ребра

            if (!search.relax(nearest, to, edge.weight))
                return; // выход из лямбды
            // Путь до to улучшился, теперь надо сообщить об этом куче
            const Weight distance = search.distance(to);
            if (pending.contains(to)) // to уже лежит в куче со старым (большим расстоянием)
                pending.decrease_key(to, distance); // уменьшаем ключ
            else
                pending.push(to, distance); // to в куче нет (раньше была Unreachable или Overflow), значит, кладём её туда.
        });
    }
    return search.finish();
}

// ---------- Выбор варианта ----------

enum class DijkstraMethod {
    Scan,
    Heap
};

template<class Weight, class T>
ShortestPaths<Weight> dijkstra(const Graph<Weight, T>& graph, int source, DijkstraMethod method)
{
    return method == DijkstraMethod::Scan
        ? dijkstra_scan(graph, source)
        : dijkstra_heap(graph, source);
}
