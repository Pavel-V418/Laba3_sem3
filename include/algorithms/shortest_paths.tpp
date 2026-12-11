// Реализация шаблона ShortestPaths. Подключается в конце shortest_paths.hpp.

template<class Weight>
ShortestPaths<Weight>::ShortestPaths() : paths_(0) {}

template<class Weight>
bool ShortestPaths<Weight>::has_source() const { return vertex_count() > 0; }

template<class Weight>
int ShortestPaths<Weight>::vertex_count() const { return paths_.get_size(); }

template<class Weight>
int ShortestPaths<Weight>::vertex_id(int index) const { return paths_.get(index).id; }

template<class Weight>
PathStatus ShortestPaths<Weight>::status(int vertex) const {
    const int index = vertex_index(vertex); // id-> позиция в массиве
    if (!has_source())
        return PathStatus::UnknownSource;
    return index < 0 ? PathStatus::UnknownVertex : paths_.get(index).status;
}

template<class Weight>
PathResult<Weight> ShortestPaths<Weight>::distance(int vertex) const {
    const int index = vertex_index(vertex);
    if (index < 0)
        return {has_source() ? PathStatus::UnknownVertex : PathStatus::UnknownSource, Weight{}};
    const auto& path = paths_.get(index);
    return {path.status, path.distance};
}

template<class Weight>
PathResult<DynamicArray<int>> ShortestPaths<Weight>::path_to(int vertex) const {
    const int position = vertex_index(vertex);
    if (position < 0)
        return {has_source() ? PathStatus::UnknownVertex : PathStatus::UnknownSource, DynamicArray<int>(0)};
    const auto state = paths_.get(position).status;
    if (state != PathStatus::Finite) // восстанавливать нечего
        return {state, DynamicArray<int>(0)};

    int length = 0;
    for (int current = position; current != -1; current = paths_.get(current).parent) // пока не дошли до источника (у него нет родителя)
        ++length;

    PathResult<DynamicArray<int>> result{PathStatus::Finite, DynamicArray<int>(length)};
    int current = position;
    for (int index = length - 1; index >= 0; --index) { // от низа к началу
        const auto& step = paths_.get(current); // ссылка на запись текущей вершины
        result.value.set(step.id, index); // кладём её id
        current = step.parent;
    }
    return result;
}

template<class Weight>
template<class T>
ShortestPaths<Weight>::ShortestPaths(const Graph<Weight, T>& graph) : paths_(graph.vertex_count()) {
    for (int index = 0; index < vertex_count(); ++index)
        paths_.get(index).id = graph.vertex_at(index).id;
}

template<class Weight>
int ShortestPaths<Weight>::vertex_index(int id) const {
    return graph_detail::find_id_index(vertex_count(), id, [this](int position) {
        return vertex_id(position);
    });
}
