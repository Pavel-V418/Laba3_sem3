// Реализация индексируемой двоичной кучи. Подключается в конце indexed_min_heap.hpp.

namespace dijkstra_detail {

template<class Weight>
IndexedMinHeap<Weight>::IndexedMinHeap(int vertex_count)
    : entries_(vertex_count), positions_(vertex_count) {
    for (int vertex = 0; vertex < vertex_count; ++vertex)
        positions_.set(-1, vertex);
}

template<class Weight>
bool IndexedMinHeap<Weight>::empty() const { return size_ == 0; }

template<class Weight>
bool IndexedMinHeap<Weight>::contains(int vertex) const { return positions_.get(vertex) != -1; }

template<class Weight>
void IndexedMinHeap<Weight>::push(int vertex, Weight priority) {
    if (contains(vertex))
        throw std::invalid_argument("Vertex is already in the heap");

    const int index = size_++;
    entries_.set({vertex, priority}, index);
    positions_.set(index, vertex);
    sift_up(index);
}

template<class Weight>
void IndexedMinHeap<Weight>::decrease_key(int vertex, Weight priority) {
    const int index = positions_.get(vertex);
    if (index == -1)
        throw std::invalid_argument("Vertex is absent from the heap"); // не произойдет, так как вызывается только при contains(to) == true

    auto& entry = entries_.get(index);
    if (entry.priority < priority)
        throw std::invalid_argument("Heap priority cannot increase");

    entry.priority = priority;
    sift_up(index);
}

template<class Weight>
int IndexedMinHeap<Weight>::pop_min() {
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

template<class Weight>
bool IndexedMinHeap<Weight>::precedes(int left, int right) const {
    const auto& a = entries_.get(left);
    const auto& b = entries_.get(right);
    return a.priority < b.priority || (a.priority == b.priority && a.vertex < b.vertex);
}

template<class Weight>
void IndexedMinHeap<Weight>::exchange(int left, int right) {
    const auto a = entries_.get(left);
    const auto b = entries_.get(right);
    entries_.set(b, left);
    entries_.set(a, right);
    positions_.set(left, b.vertex);
    positions_.set(right, a.vertex);
}

template<class Weight>
void IndexedMinHeap<Weight>::sift_up(int index) {
    while (index > 0) { // Пока элемент находится ниже корня, у него есть родитель, с которым можно сравнить его приоритет
        const int parent = (index - 1) / 2;
        if (!precedes(index, parent)) // должен ли текущий элемент извлекаться раньше родителя
            break;
        exchange(index, parent);
        index = parent;
    }
}

template<class Weight>
void IndexedMinHeap<Weight>::sift_down(int index) {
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

} // Пространство имён dijkstra_detail
