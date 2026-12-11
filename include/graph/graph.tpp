// Реализация шаблонов графа. Подключается в конце graph.hpp.

namespace graph_detail {

// Поиск позиции элемента по его ID в отсортированном массиве
// size - кол-во эл-ов в массиве по которому мы сейчас ищем (vertex_count()/edge_count())
// id - искомого объекта
template<class IdAt> // функция чтения id позиции, которую мы подставляем в поиск (зависит от того, что мы ищем)
int find_id_index(int size, int id, IdAt id_at) {
    if (size == 0 || id < id_at(0))
        return -1; // т.к. id идут по возрастанию
    const int offset = id - id_at(0);
    if (offset < size && id_at(offset) == id)
        return offset;

    // бинарный поиск (O(logN))
    int left = 0;
    int right = size;
    while (left < right) {
        const int middle = left + (right - left) / 2;
        if (id_at(middle) < id)
            left = middle + 1;
        else
            right = middle;
    }
    if (left < size && id_at(left) == id)
        return left;
    return -1;
}

}

// ---------- Graph ----------

template<class Weight, class T>
Graph<Weight, T>::Graph(int vertex_count)
    : vertices_(vertex_count), next_vertex_id_(vertex_count) {
    for (int index = 0; index < vertex_count; ++index)
        vertices_.get(index).id = index;
}

template<class Weight, class T>
Graph<Weight, T>& Graph<Weight, T>::operator=(const Graph& other) {
    if (this != &other) {
        DynamicArray<Vertex<T>> vertices(other.vertices_);
        DynamicArray<Edge<Weight>> edges(other.edges_);
        replace_contents(vertices, edges);
        next_vertex_id_ = other.next_vertex_id_;
        next_edge_id_ = other.next_edge_id_;
    }
    return *this;
}

template<class Weight, class T>
int Graph<Weight, T>::vertex_count() const { return vertices_.get_size(); }

template<class Weight, class T>
int Graph<Weight, T>::edge_count() const { return edges_.get_size(); }

// Вершины
template<class Weight, class T>
bool Graph<Weight, T>::has_vertex(VertexId id) const {
    return find_vertex(id) != -1;
}

template<class Weight, class T>
Option<Vertex<T>> Graph<Weight, T>::vertex(VertexId id) const {
    const int index = find_vertex(id);
    return index < 0 ? Option<Vertex<T>>{} : Option<Vertex<T>>{vertex_at(index)};
}

template<class Weight, class T>
const Vertex<T>& Graph<Weight, T>::vertex_at(int index) const {
    return vertices_.get(index);
}

template<class Weight, class T>
const DynamicArray<Vertex<T>>& Graph<Weight, T>::vertices() const { return vertices_; }

template<class Weight, class T>
Option<int> Graph<Weight, T>::vertex_index(VertexId id) const {
    const int index = find_vertex(id);
    return index < 0 ? Option<int>{} : Option<int>{index};
}

template<class Weight, class T>
VertexId Graph<Weight, T>::add_vertex(const T& data) {
    if (next_vertex_id_ == std::numeric_limits<VertexId>::max()) // проверка на переполнение (критичная ситуация)
        throw std::length_error("Too many graph vertices");

    const int index = vertex_count(); // позиция новой вершины
    const T stored_data(data); // копируем данные до изменения массива (data может указывать внутрь графа)
    vertices_.resize(index + 1);
    try { // например string может выбросить искл
        vertices_.get(index).data = stored_data; // записываем данные в новую вершину
    } catch (...) {
        vertices_.resize(index);
        throw;
    }
    const VertexId id = next_vertex_id_++;
    vertices_.get(index).id = id; // запись id в вершину
    return id;
}

template<class Weight, class T>
bool Graph<Weight, T>::set_vertex_data(VertexId id, const T& data) {
    const int index = find_vertex(id);
    if (index < 0)
        return false;
    vertices_.get(index).data = data;
    return true;
}

template<class Weight, class T>
bool Graph<Weight, T>::remove_vertex(VertexId id) {
    const int removed_index = find_vertex(id);
    if (removed_index == -1)
        return false;

    // Собираем новое содержимое отдельно и подменяем его в конце
    DynamicArray<Vertex<T>> vertices(vertex_count() - 1);
    DynamicArray<Edge<Weight>> edges(0);
    int next = 0; // куда записывать сл вершину
    for (int index = 0; index < vertex_count(); ++index) {
        if (index == removed_index)
            continue;
        const auto& original = vertex_at(index); // откуда читаем
        auto& survivor = vertices.get(next++); // куда записываем
        survivor.id = original.id;
        survivor.data = original.data;
    }
    for (int index = 0; index < edge_count(); ++index) {
        const auto& record = edges_.get(index);
        if (record.from != id && record.to != id) // ребро не связано с данной верш
            append_edge_to(vertices, edges, record, require_index_in(vertices, record.from),
                           require_index_in(vertices, record.to));
    }
    replace_contents(vertices, edges);
    return true;
}

template<class Weight, class T>
void Graph<Weight, T>::clear() {
    DynamicArray<Vertex<T>> vertices(0);
    DynamicArray<Edge<Weight>> edges(0);
    replace_contents(vertices, edges);
}

// Рёбра
template<class Weight, class T>
const DynamicArray<Edge<Weight>>& Graph<Weight, T>::edges() const { return edges_; }

template<class Weight, class T>
Option<Edge<Weight>> Graph<Weight, T>::edge(EdgeId id) const {
    const int index = find_edge(id);
    return index < 0 ? Option<Edge<Weight>>{} : Option<Edge<Weight>>{edges_.get(index)};
}

template<class Weight, class T>
bool Graph<Weight, T>::has_edge(VertexId from, VertexId to) const {
    const int from_index = find_vertex(from);
    if (from_index == -1 || !has_vertex(to))
        return false;

    const auto& incident = vertex_at(from_index).incident_edges;
    for (int index = 0; index < incident.get_length(); ++index) {
        Edge<Weight> oriented{}; // пустое ребро, которое orient заполняет
        // можно ли по тек. ребру выйти в from
        if (orient(edge_record(incident.get(index)), from, oriented) && oriented.to == to)
            return true;
    }
    return false;
}

template<class Weight, class T>
Option<MutableArraySequence<Edge<Weight>>> Graph<Weight, T>::edges_between(VertexId from, VertexId to) const {
    const int from_index = find_vertex(from);
    if (from_index < 0 || !has_vertex(to))
        return {};
    MutableArraySequence<Edge<Weight>> matches;
    for_each_outgoing_at(from_index, [&](const Edge<Weight>& edge) { // перебираются все рёбра, по которым можно выйти из нач.верш
        if (edge.to == to)
            matches.append(edge);
    });
    return matches;
}

template<class Weight, class T>
AddEdgeResult Graph<Weight, T>::add_edge(VertexId from, VertexId to, Weight weight) {
    const int from_index = find_vertex(from);
    const int to_index = find_vertex(to);
    if (from_index < 0 || to_index < 0)
        return {EdgeEditStatus::VertexNotFound};
    if (!valid_weight(weight))
        return {EdgeEditStatus::InvalidWeight};
    if (edge_count() == std::numeric_limits<int>::max() // проверка на переполнение
        || next_edge_id_ == std::numeric_limits<EdgeId>::max())
        throw std::length_error("Too many graph edges");

    append_edge({next_edge_id_, from, to, weight}, from_index, to_index);
    return {EdgeEditStatus::Success, next_edge_id_++};
}

template<class Weight, class T>
EdgeEditStatus Graph<Weight, T>::set_edge_weight(EdgeId id, Weight weight) {
    const int index = find_edge(id);
    if (index < 0)
        return EdgeEditStatus::EdgeNotFound;
    if (!valid_weight(weight))
        return EdgeEditStatus::InvalidWeight;
    edges_.get(index).weight = weight;
    return EdgeEditStatus::Success;
}

template<class Weight, class T>
bool Graph<Weight, T>::remove_edge(EdgeId id) {
    const int index = find_edge(id);
    if (index == -1)
        return false;
    const auto record = edges_.get(index);
    auto& from = vertices_.get(require_vertex_index(record.from)).incident_edges; // ссылка на список инц рёбер
    from.remove_at(find_incident_edge(from, id));
    if (record.from != record.to) { // не петля
        auto& to = vertices_.get(require_vertex_index(record.to)).incident_edges;
        to.remove_at(find_incident_edge(to, id));
    }
    for (int i = index + 1; i < edge_count(); ++i)
        edges_.set(edges_.get(i), i - 1);
    edges_.resize(edge_count() - 1);
    return true;
}

// ---------- Обход соседей вершины ----------
template<class Weight, class T>
Option<MutableArraySequence<Edge<Weight>>> Graph<Weight, T>::outgoing(VertexId id) const {
    const int index = find_vertex(id);
    if (index < 0)
        return {};
    return outgoing_at(index);
}

template<class Weight, class T>
MutableArraySequence<Edge<Weight>> Graph<Weight, T>::outgoing_at(int index) const {
    MutableArraySequence<Edge<Weight>> matches;
    for_each_outgoing_at(index, [&](const Edge<Weight>& edge) { matches.append(edge); });
    return matches;
}

template<class Weight, class T>
template<class Visit>
void Graph<Weight, T>::for_each_outgoing_at(int index, Visit visit) const {
    const auto& source = vertex_at(index); // выбранная вершина
    const auto& incident = source.incident_edges; // её инц рёбра
    for (int position = 0; position < incident.get_length(); ++position) {
        const auto& record = edge_record(incident.get(position)); // находим запись ребра в массиве рёбер
        Edge<Weight> oriented{};
        if (orient(record, source.id, oriented)) // решает наследник
            visit(oriented);
    }
}

template<class Weight, class T>
template<class Visit>
void Graph<Weight, T>::for_each_incoming_at(int index, Visit visit) const {
    const auto& target = vertex_at(index); // выбранная вершина
    const auto& incident = target.incident_edges; // её инц рёбра
    for (int position = 0; position < incident.get_length(); ++position) {
        const auto& record = edge_record(incident.get(position));
        Edge<Weight> oriented{};
        if (orient(reversed(record), target.id, oriented)) // решает наследник
            visit(reversed(oriented));
    }
}

template<class Weight, class T>
Option<MutableArraySequence<Edge<Weight>>> Graph<Weight, T>::incoming(VertexId id) const {
    const int index = find_vertex(id);
    if (index < 0)
        return {};
    MutableArraySequence<Edge<Weight>> matches;
    for_each_incoming_at(index, [&](const Edge<Weight>& edge) { matches.append(edge); });
    return matches;
}

template<class Weight, class T>
Edge<Weight> Graph<Weight, T>::reversed(const Edge<Weight>& record) {
    return {record.id, record.to, record.from, record.weight};
}

template<class Weight, class T>
const Edge<Weight>& Graph<Weight, T>::edge_record(EdgeId id) const {
    return edges_.get(require_edge(id));
}

template<class Weight, class T>
int Graph<Weight, T>::find_vertex(VertexId id) const {
    return graph_detail::find_id_index(vertex_count(), id, [this](int index) {
        return vertex_at(index).id;
    });
}

template<class Weight, class T>
int Graph<Weight, T>::require_vertex_index(VertexId id) const {
    const int index = find_vertex(id);
    if (index == -1)
        throw std::logic_error("Vertex ID is outside the graph"); // Нарушено правило графа: оба конца каждого ребра должны существовать
    return index;
}

template<class Weight, class T>
int Graph<Weight, T>::require_index_in(const DynamicArray<Vertex<T>>& vertices, VertexId id) {
    const int index = graph_detail::find_id_index(vertices.get_size(), id, [&vertices](int position) {
        return vertices.get(position).id;
    });
    if (index == -1)
        throw std::logic_error("Vertex ID is outside the graph");
    return index;
}

// Поиск рёбер
template<class Weight, class T>
int Graph<Weight, T>::find_edge(EdgeId id) const {
    return graph_detail::find_id_index(edge_count(), id, [this](int index) {
        return edges_.get(index).id; // по этой лямбде возвращается id ребра
    });
}

template<class Weight, class T>
int Graph<Weight, T>::require_edge(EdgeId id) const {
    const int index = find_edge(id);
    if (index == -1)
        throw std::logic_error("Edge ID is outside the graph"); // граф хранит ссылку на отсутствующую запись => критично
    return index;
}

template<class Weight, class T>
int Graph<Weight, T>::find_incident_edge(const MutableArraySequence<EdgeId>& incident, EdgeId id) {
    for (int index = 0; index < incident.get_length(); ++index) {
        if (incident.get(index) == id)
            return index;
    }
    throw std::logic_error("Missing incident edge ID");
}

// Изменение хранилища
template<class Weight, class T>
bool Graph<Weight, T>::valid_weight(Weight weight) {
    if constexpr (std::is_floating_point_v<Weight>) // проверка на тип double
        return std::isfinite(weight) && weight >= Weight{};
    return weight >= Weight{};
}

template<class Weight, class T>
void Graph<Weight, T>::append_edge(const Edge<Weight>& record, int from_index, int to_index) {
    append_edge_to(vertices_, edges_, record, from_index, to_index);
}

template<class Weight, class T>
void Graph<Weight, T>::append_edge_to(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges,
                                      const Edge<Weight>& record, int from_index, int to_index) {
    const int index = edges.get_size(); // позиция под ребро (конец массива)
    edges.resize(index + 1);
    try {
        auto& from = vertices.get(from_index).incident_edges;// список инц рёбер
        from.append(record.id); // добавляем ребро в список инцидентных рёбер вершины
        try {
            if (from_index != to_index) // не петля
                vertices.get(to_index).incident_edges.append(record.id);
        } catch (...) {
            from.remove_at(from.get_length() - 1);
            throw;
        }
    } catch (...) {
        edges.resize(index);
        throw;
    }
    edges.set(record, index); // записываем ребро
}

template<class Weight, class T>
void Graph<Weight, T>::replace_contents(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges) noexcept {
    vertices_.swap(vertices);
    edges_.swap(edges);
}

// ---------- DirectedGraph ----------

template<class Weight, class T>
DirectedGraph<Weight, T>::DirectedGraph(int count) : Graph<Weight, T>(count) {}

template<class Weight, class T>
GraphKind DirectedGraph<Weight, T>::kind() const { return GraphKind::Directed; }

template<class Weight, class T>
Option<int> DirectedGraph<Weight, T>::in_degree(VertexId id) const {
    const auto position = this->vertex_index(id);
    if (!position.has_value())
        return {};
    int result = 0;
    this->for_each_incoming_at(position.get_value(), [&](const Edge<Weight>&) { ++result; });
    return result;
}

template<class Weight, class T>
Option<int> DirectedGraph<Weight, T>::out_degree(VertexId id) const {
    const auto position = this->vertex_index(id);
    if (!position.has_value())
        return {};
    int result = 0;
    this->for_each_outgoing_at(position.get_value(), [&](const Edge<Weight>&) { ++result; });
    return result;
}

template<class Weight, class T>
bool DirectedGraph<Weight, T>::orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const {
    if (record.from != at) // стоим в конце дуги (->v). Из неё выйти нельзя
        return false;
    out = record;
    return true;
}

// ---------- UndirectedGraph ----------

template<class Weight, class T>
UndirectedGraph<Weight, T>::UndirectedGraph(int count) : Graph<Weight, T>(count) {}

template<class Weight, class T>
GraphKind UndirectedGraph<Weight, T>::kind() const { return GraphKind::Undirected; }

template<class Weight, class T>
Option<long long> UndirectedGraph<Weight, T>::degree(VertexId id) const {
    const auto position = this->vertex_index(id);
    if (!position.has_value())
        return {};
    long long result = 0;
    this->for_each_outgoing_at(position.get_value(), [&](const Edge<Weight>& edge) {
        result += edge.to == id ? 2 : 1;
    });
    return result;
}

template<class Weight, class T>
bool UndirectedGraph<Weight, T>::orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const {
    if (record.from == at) {
        out = record;
        return true;
    }
    if (record.to == at) {
        out = this->reversed(record);
        return true;
    }
    return false;
}

namespace graph_detail {

template<class Weight, class T>
int target_index(const Graph<Weight, T>& graph, const Edge<Weight>& edge) {
    return graph.vertex_index(edge.to).get_value();
}

} // Пространство имён graph_detail

template<class Weight, class T>
std::unique_ptr<Graph<Weight, T>> make_graph(int count, GraphKind kind) {
    if (kind == GraphKind::Directed)
        return std::make_unique<DirectedGraph<Weight, T>>(count);
    return std::make_unique<UndirectedGraph<Weight, T>>(count);
}
