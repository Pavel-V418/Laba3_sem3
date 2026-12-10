#pragma once

#include "graph/graph.h"

enum class ColoringStatus {
    Success,
    SelfLoop // в графе есть петля
};

// Результат раскраски. Снаружи только читается: изменить его может лишь greedy_color.
class GraphColoring {
public:
    ColoringStatus status() const { return status_; }
    int color_count() const { return color_count_; }
    // Цвета в порядке вершин на момент раскраски (по позиции, не по id).
    const DynamicArray<int>& colors() const { return colors_; }

    // Пустой Option, если вершины с таким id не было в раскрашенном графе.
    Option<int> color(int id) const {
        const int index = graph_detail::find_id_index(vertex_ids_.get_size(), id, [this](int position) {
            return vertex_ids_.get(position);
        });
        if (index == -1)
            return {};
        return colors_.get(index);
    }

private:
    template<class Weight, class T>
    friend GraphColoring greedy_color(const Graph<Weight, T>& graph); // переписывает поля класса

    explicit GraphColoring(int vertex_count, ColoringStatus state = ColoringStatus::Success)
        : status_(state), colors_(vertex_count), vertex_ids_(vertex_count) {}

    ColoringStatus status_;
    DynamicArray<int> colors_;
    int color_count_ = 0;
    DynamicArray<int> vertex_ids_;
};

// Обходим вершины по порядку и назначаем каждой наименьший доступный положительный номер цвета.
template<class Weight, class T>
GraphColoring greedy_color(const Graph<Weight, T>& graph){
    // проверка петель
    for (int i = 0; i < graph.edge_count(); ++i) {
        const auto& edge = graph.edges().get(i);
        if (edge.from == edge.to)
            return GraphColoring(0, ColoringStatus::SelfLoop);
    }

    const int vertex_count = graph.vertex_count();
    GraphColoring result(vertex_count);
    DynamicArray<int> blocked_at(vertex_count); // таблица занятых цветов

    for (int vertex = 0; vertex < vertex_count; ++vertex){
        result.colors_.set(0, vertex);
        result.vertex_ids_.set(graph.vertex_at(vertex).id, vertex);
        blocked_at.set(-1, vertex);
    } // начальные значения

    // красим вершины по порядку индексов (жадность) - каждая вершина получает цвет один раз, и потом он не меняется
    for (int vertex = 0; vertex < vertex_count; ++vertex){
        // Помечаем цвет уже раскрашенного соседа как занятый для текущей вершины
        auto block_neighbor = [&](int neighbor) {
            const int color = result.colors_.get(neighbor);
            if (color > 0)
                blocked_at.set(vertex, color - 1);
        };

        // Соседи, в которые можно выйти из vertex (в неорграфе это все соседи)
        graph.for_each_outgoing_at(vertex, [&](const Edge<Weight>& edge) {
            block_neighbor(graph_detail::target_index(graph, edge));
        });

        // В орграфе есть ещё соседи, из которых можно войти в vertex.
        if (graph.kind() == GraphKind::Directed) {
            graph.for_each_incoming_at(vertex, [&](const Edge<Weight>& edge) {
                block_neighbor(graph.vertex_index(edge.from).get_value());
            });
        }

        // Отмечаем занятые цвета индексом текущей вершины. Метки предыдущих вершин можно оставить.
        int color = 1;
        while (color <= result.color_count_ && blocked_at.get(color - 1) == vertex)
            ++color;
        // красим
        result.colors_.set(color, vertex);
        if (color > result.color_count_)
            result.color_count_ = color;
    }
    return result;
}
