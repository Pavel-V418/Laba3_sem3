#pragma once

#include <stdexcept>

#include "LR2/dynamicArray.hpp"

namespace dijkstra_detail {

template<class Weight>
class IndexedMinHeap { // индексируемая двоичная минимальная куча
public:
    explicit IndexedMinHeap(int vertex_count);

    bool empty() const;
    bool contains(int vertex) const; // лежит ли эта вершина в куче

    void push(int vertex, Weight priority); // зачем эксепшн

    void decrease_key(int vertex, Weight priority); // Изменить приоритет конкретной вершины

    int pop_min(); // Выбрать ближайшую вершину среди тех, которые ожидают обработки

private:
    struct Entry { // элемент кучи
        int vertex = 0; // позиция вершины в графе
        Weight priority{}; // приоритет этой вершины (В Дейкстре это лучшее известное расстояние от источника до неё)
    };

    bool precedes(int left, int right) const;

    void exchange(int left, int right);

    void sift_up(int index); // поднимает элемент к началу (минимуму)

    void sift_down(int index); // восстанавливает порядок после pop_min()

    DynamicArray<Entry> entries_; // содержимое кучи
    DynamicArray<int> positions_; // где в куче лежит конкретная вершина (индекс массива - номер вершины)
    int size_ = 0;
};

} // Пространство имён dijkstra_detail

#include "indexed_min_heap.tpp"
