#pragma once

#include <stdexcept>

#include "LR2/dynamicArray.h"

namespace dijkstra_detail {

template<class Weight>
class IndexedMinHeap { // индексируемая двоичная минимальная куча
public:
    explicit IndexedMinHeap(int vertex_count)
        : entries_(vertex_count), positions_(vertex_count) {
        for (int vertex = 0; vertex < vertex_count; ++vertex)
            positions_.set(-1, vertex);
    }

    bool empty() const { return size_ == 0; }
    bool contains(int vertex) const { return positions_.get(vertex) != -1; } // лежит ли эта вершина в куче

    void push(int vertex, Weight priority) {
        if (contains(vertex))
            throw std::invalid_argument("Vertex is already in the heap");

        const int index = size_++;
        entries_.set({vertex, priority}, index);
        positions_.set(index, vertex);
        sift_up(index);
    }

    void decrease_key(int vertex, Weight priority) { // Изменить приоритет конкретной вершины
        const int index = positions_.get(vertex);
        if (index == -1)
            throw std::invalid_argument("Vertex is absent from the heap"); // не произойдет, так как вызывается только при contains(to) == true

        auto& entry = entries_.get(index);
        if (entry.priority < priority)
            throw std::invalid_argument("Heap priority cannot increase");

        entry.priority = priority;
        sift_up(index);
    }

    int pop_min() { // Выбрать ближайшую вершину среди тех, которые ожидают обработки
        if (empty())
            throw std::out_of_range("Cannot extract from an empty heap");

        const int vertex = entries_.get(0).vertex;
        --size_;
        if (!empty()) {
            const auto last = entries_.get(size_); // последний элемент до уменьшения размера
            entries_.set(last, 0);
            positions_.set(0, last.vertex);
            sift_down(0);
        }
        positions_.set(-1, vertex); // извлечённая вершина покинула кучу
        return vertex;
    }

private:
    struct Entry { // элемент кучи
        int vertex = 0; // позиция вершины в графе
        Weight priority{}; // приоритет этой вершины (В Дейкстре это лучшее известное расстояние от источника до неё)
    };

    bool precedes(int left, int right) const {
        const auto& a = entries_.get(left);
        const auto& b = entries_.get(right);
        return a.priority < b.priority || (a.priority == b.priority && a.vertex < b.vertex);
    }

    void exchange(int left, int right) {
        const auto a = entries_.get(left);
        const auto b = entries_.get(right);
        entries_.set(b, left);
        entries_.set(a, right);
        positions_.set(left, b.vertex);
        positions_.set(right, a.vertex);
    }

    void sift_up(int index) { // поднимает элемент к началу (минимуму)
        while (index > 0) { // Пока элемент находится ниже корня, у него есть родитель, с которым можно сравнить его приоритет
            const int parent = (index - 1) / 2;
            if (!precedes(index, parent)) // должен ли текущий элемент извлекаться раньше родителя
                break;
            exchange(index, parent);
            index = parent;
        }
    }

    void sift_down(int index) { // восстанавливает порядок после pop_min()
        while (index < size_ / 2) { // есть ли куда спускаться (у текущего элемента есть хотя бы левый ребёнок)
            int child = 2 * index + 1; // лев ребёнок (будем сравнивать с родителем)
            const int right = child + 1; // прав ребёнок
            //  precedes(right, child) - правый ребёнок должен извлекаться раньше левого?
            if (right < size_ && precedes(right, child)) // из 2-х детей выбираем того, кто должен идти раньше
                child = right;
            if (!precedes(child, index)) // нужен ли обмен
                break;
            exchange(index, child);
            index = child;
        }
    }

    DynamicArray<Entry> entries_; // содержимое кучи
    DynamicArray<int> positions_; // где в куче лежит конкретная вершина (индекс массива - номер вершины)
    int size_ = 0;
};

} // Пространство имён dijkstra_detail
