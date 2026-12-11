#pragma once

#include "graph/graph.hpp"

enum class ColoringStatus {
    Success,
    SelfLoop // в графе есть петля
};

// Результат раскраски. Снаружи только читается: изменить его может лишь greedy_color.
class GraphColoring {
public:
    ColoringStatus status() const;
    int color_count() const;
    // Цвета в порядке вершин на момент раскраски (по позиции, не по id).
    const DynamicArray<int>& colors() const;

    // Пустой Option, если вершины с таким id не было в раскрашенном графе.
    Option<int> color(int id) const;

private:
    template<class Weight, class T>
    friend GraphColoring greedy_color(const Graph<Weight, T>& graph); // переписывает поля класса

    explicit GraphColoring(int vertex_count, ColoringStatus state = ColoringStatus::Success);

    ColoringStatus status_;
    DynamicArray<int> colors_;
    int color_count_ = 0;
    DynamicArray<int> vertex_ids_;
};

// Обходим вершины по порядку и назначаем каждой наименьший доступный положительный номер цвета.
template<class Weight, class T>
GraphColoring greedy_color(const Graph<Weight, T>& graph);

#include "graph_coloring.tpp"
