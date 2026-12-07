#pragma once

#include <stdexcept>

#include "LR2/dynamicArray.h"

namespace dijkstra_detail {

// Каждая позиция вершины из диапазона [0, vertex_count) встречается в куче не более одного раза.
template<class Weight>
class IndexedMinHeap {
public:
    explicit IndexedMinHeap(int vertex_count)
        : entries_(vertex_count), positions_(vertex_count) {
        for (int vertex = 0; vertex < vertex_count; ++vertex)
            positions_.set(-1, vertex);
    }

    bool empty() const { return size_ == 0; }
    bool contains(int vertex) const { return positions_.get(vertex) != -1; }

    void push(int vertex, Weight priority) {
        if (contains(vertex))
            throw std::invalid_argument("Vertex is already in the heap");

        const int index = size_++;
        entries_.set({vertex, priority}, index);
        positions_.set(index, vertex);
        sift_up(index);
    }

    void decrease_key(int vertex, Weight priority) {
        const int index = positions_.get(vertex);
        if (index == -1)
            throw std::invalid_argument("Vertex is absent from the heap");

        auto& entry = entries_.get(index);
        if (entry.priority < priority)
            throw std::invalid_argument("Heap priority cannot increase");

        entry.priority = priority;
        sift_up(index);
    }

    int pop_min() {
        if (empty())
            throw std::out_of_range("Cannot extract from an empty heap");

        const int vertex = entries_.get(0).vertex;
        --size_;
        if (!empty()) {
            const auto last = entries_.get(size_);
            entries_.set(last, 0);
            positions_.set(0, last.vertex);
            sift_down(0);
        }
        positions_.set(-1, vertex);
        return vertex;
    }

private:
    struct Entry {
        int vertex = 0;
        Weight priority{};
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

    void sift_up(int index) {
        while (index > 0) {
            const int parent = (index - 1) / 2;
            if (!precedes(index, parent))
                break;
            exchange(index, parent);
            index = parent;
        }
    }

    void sift_down(int index) {
        while (index < size_ / 2) {
            int child = 2 * index + 1;
            const int right = child + 1;
            if (right < size_ && precedes(right, child))
                child = right;
            if (!precedes(child, index))
                break;
            exchange(index, child);
            index = child;
        }
    }

    DynamicArray<Entry> entries_;
    DynamicArray<int> positions_;
    int size_ = 0;
};

} // Пространство имён dijkstra_detail
