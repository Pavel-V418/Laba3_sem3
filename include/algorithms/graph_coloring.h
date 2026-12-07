#pragma once

#include <stdexcept>

#include "graph/graph.h"

enum class ColoringStatus { Success, DirectedGraph, SelfLoop };

struct GraphColoring {
    ColoringStatus status;
    // Цвета хранятся в порядке вершин на момент раскраски.
    DynamicArray<int> colors;
    int color_count = 0;

    int color(int id) const {
        const int index = graph_detail::find_id_index(vertex_ids_.get_size(), id, [this](int position) {
            return vertex_ids_.get(position);
        });
        if (index == -1)
            throw std::out_of_range("Vertex ID is outside the coloring result");
        return colors.get(index);
    }

private:
    template<class Weight, class T>
    friend GraphColoring greedy_color(const Graph<Weight, T>& graph);

    explicit GraphColoring(int vertex_count, ColoringStatus state = ColoringStatus::Success)
        : status(state), colors(vertex_count), vertex_ids_(vertex_count) {}

    DynamicArray<int> vertex_ids_;
};

// Обходим вершины по порядку и назначаем каждой наименьший доступный положительный номер цвета.
template<class Weight, class T>
GraphColoring greedy_color(const Graph<Weight, T>& graph)
{
    if (graph.kind() != GraphKind::Undirected)
        return GraphColoring(0, ColoringStatus::DirectedGraph);
    for (int i = 0; i < graph.edge_count(); ++i) {
        const auto& edge = graph.edges().get(i);
        if (edge.from == edge.to)
            return GraphColoring(0, ColoringStatus::SelfLoop);
    }

    const int vertex_count = graph.vertex_count();
    GraphColoring result(vertex_count);
    DynamicArray<int> blocked_at(vertex_count);
    for (int vertex = 0; vertex < vertex_count; ++vertex)
    {
        result.colors.set(0, vertex);
        result.vertex_ids_.set(graph.vertex_at(vertex).id, vertex);
        blocked_at.set(-1, vertex);
    }

    for (int vertex = 0; vertex < vertex_count; ++vertex)
    {
        graph.for_each_outgoing_at(vertex, [&](const Edge<Weight>& edge) {
            const int neighbor = graph.vertex_index(edge.to).get_value();

            const int color = result.colors.get(neighbor);
            if (color > 0)
                blocked_at.set(vertex, color - 1);
        });

        // Отмечаем занятые цвета индексом текущей вершины. Метки предыдущих вершин можно оставить.
        int color = 1;
        while (color <= result.color_count && blocked_at.get(color - 1) == vertex)
            ++color;

        result.colors.set(color, vertex);
        if (color > result.color_count)
            result.color_count = color;
    }
    return result;
}
