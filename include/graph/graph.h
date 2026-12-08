#pragma once

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>

#include "LR2/option.h"
#include "LR2/dynamicArray.h"
#include "LR2/mutableArraySequence.h"

enum class GraphKind {
    Directed, // Ориентированный граф.
    Undirected // Неориентированный граф.
};

using VertexId = int;
using EdgeId = int;

template<typename T>
struct Vertex {
    VertexId id{};
    T data{};
    MutableArraySequence<EdgeId> incident_edges;
};

template<class Weight>
struct Edge {
    EdgeId id;
    VertexId from;
    VertexId to;
    Weight weight;
};

enum class EdgeEditStatus {
    Success,
    VertexNotFound,
    EdgeNotFound,
    InvalidWeight
};

struct AddEdgeResult {
    EdgeEditStatus status;
    EdgeId id = 0;
};

namespace graph_detail { // данная фу-я используется не только в графе, но и в ShortestPaths, GraphColoring => вызов напрямую для всех них

// Поиск позиции элемента по его ID в отсортированном массиве
// size - кол-во эл-ов в массиве по которому мы сейчас ищем (при поиске вершины/ребра - vertex_count()/edge_count())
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

} // Пространство имён graph_detail

template<class Weight, class T = int>
class Graph {
    // Тип веса проверяется при компиляции. Разрешены целые типы и типы с плавающей точкой, кроме bool.
    static_assert(std::is_arithmetic_v<Weight> && !std::is_same_v<Weight, bool>,
                  "Graph weights must be integers or floating-point numbers");

protected:
    Graph(int vertex_count, GraphKind kind)
        : vertices_(vertex_count), kind_(kind), next_vertex_id_(vertex_count) {
        for (int index = 0; index < vertex_count; ++index)
            vertices_.get(index).id = index;
    }


    Graph(const Graph&) = default; // Контейнеры самостоятельно копируют своё содержимое.

    Graph& operator=(const Graph& other) {
        if (this != &other) {
            Graph copy(other);
            replace_contents(copy);
            next_vertex_id_ = copy.next_vertex_id_;
            next_edge_id_ = copy.next_edge_id_;
        }
        return *this;
    }

public:
    virtual ~Graph() = default;

    int vertex_count() const { return vertices_.get_size(); }
    int edge_count() const { return edges_.get_size(); }
    GraphKind kind() const { return kind_; }

    bool has_vertex(VertexId id) const {
        return find_vertex(id) != -1;
    }

    // вершина по id
    const Vertex<T>& vertex(VertexId id) const {
        return vertex_at(require_vertex_index(id));
    }

    // вершина по позиции в массиве
    const Vertex<T>& vertex_at(int index) const {
        return vertices_.get(index);
    }

    Option<int> vertex_index(VertexId id) const {
        const int index = find_vertex(id);
        return index < 0 ? Option<int>{} : Option<int>{index};
    }

    void set_vertex_data(VertexId id, const T& data) {
        vertices_.get(require_vertex_index(id)).data = data;
    }

    VertexId add_vertex(const T& data = T{}) {
        if (next_vertex_id_ == std::numeric_limits<VertexId>::max()) // проверка на переполнение (критичная ситуация)
            throw std::length_error("Too many graph vertices");

        const int index = vertex_count(); // позиция новой вершины
        const T stored_data(data);
        vertices_.resize(index + 1);
        try {
            vertices_.get(index).data = stored_data; // записываем данные в новую вершину (здесь могут быть исключения)
        } catch (...) {
            vertices_.resize(index);
            throw;
        }
        const VertexId id = next_vertex_id_++;
        vertices_.get(index).id = id; // запись id в вершину
        return id;
    }

    // Удаляем вершину и все её рёбра
    bool remove_vertex(VertexId id) {
        const int removed_index = find_vertex(id);
        if (removed_index == -1)
            return false;

        Graph remaining(vertex_count() - 1, kind_);
        int next = 0; // куда записывать сл вершину
        for (int index = 0; index < vertex_count(); ++index) {
            if (index == removed_index)
                continue;
            const auto& original = vertex_at(index); // откуда читаем
            auto& survivor = remaining.vertices_.get(next++); // куда записываем
            survivor.id = original.id;
            survivor.data = original.data;
        }
        for (int index = 0; index < edge_count(); ++index) {
            const auto& record = edges_.get(index);
            if (record.from != id && record.to != id)
                remaining.append_edge(record, remaining.require_vertex_index(record.from),
                                      remaining.require_vertex_index(record.to));
        }
        replace_contents(remaining);
        return true;
    }

    void clear() {
        Graph empty(0, kind_);
        replace_contents(empty);
    }

    // Возврат посл-ти рёбер, по которым можно выйти из данной вершины
    MutableArraySequence<Edge<Weight>> outgoing(VertexId id) const {
        return outgoing_at(require_vertex_index(id));
    }

    MutableArraySequence<Edge<Weight>> outgoing_at(int index) const {
        MutableArraySequence<Edge<Weight>> matches;
        for_each_outgoing_at(index, [&](const Edge<Weight>& edge) { matches.append(edge); });
        return matches;
    }

    // обходит рёбра, по которым можно выйти из вершины на позиции index, и для каждого вызывает переданную функцию visit
    // При обходе неориентированного графа текущая вершина считается началом ребра.
    template<class Visit>
    void for_each_outgoing_at(int index, Visit visit) const {
        const auto& source = vertex_at(index); // выбранная вершина
        const auto& incident = source.incident_edges; // её инц рёбра
        for (int position = 0; position < incident.get_length(); ++position) {
            const auto& record = edge_record(incident.get(position)); // находим запись ребра в массиве рёбер
            if (record.from == source.id) // верш вых
                visit(record);
            else if (kind_ == GraphKind::Undirected)
                visit(Edge<Weight>{record.id, record.to, record.from, record.weight}); // to и from поменяли местами
        }
    }

    Option<Edge<Weight>> edge(EdgeId id) const {
        const int index = find_edge(id);
        return index < 0 ? Option<Edge<Weight>>{} : Option<Edge<Weight>>{edges_.get(index)};
    }

    // Кратные рёбра сохраняются. Петля записывается в список рёбер вершины один раз.
    AddEdgeResult add_edge(VertexId from, VertexId to, Weight weight) {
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

    bool remove_edge(EdgeId id) {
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

    EdgeEditStatus set_edge_weight(EdgeId id, Weight weight) {
        const int index = find_edge(id);
        if (index < 0)
            return EdgeEditStatus::EdgeNotFound;
        if (!valid_weight(weight))
            return EdgeEditStatus::InvalidWeight;
        edges_.get(index).weight = weight;
        return EdgeEditStatus::Success;
    }

    const DynamicArray<Edge<Weight>>& edges() const { return edges_; }

    bool has_edge(VertexId from, VertexId to) const {
        const int from_index = find_vertex(from);
        if (from_index == -1 || !has_vertex(to))
            return false;

        const auto& incident = vertex_at(from_index).incident_edges;
        for (int index = 0; index < incident.get_length(); ++index) {
            const auto& record = edge_record(incident.get(index));
            if ((record.from == from && record.to == to)
                || (kind_ == GraphKind::Undirected && record.to == from && record.from == to))
                return true;
        }
        return false;
    }

    // все рёбра между from и to вершинами
    MutableArraySequence<Edge<Weight>> edges_between(VertexId from, VertexId to) const {
        const int from_index = require_vertex_index(from);
        require_vertex_index(to); // проверка на существование to (обязана существовать, поэтому исключение )
        MutableArraySequence<Edge<Weight>> matches;
        for_each_outgoing_at(from_index, [&](const Edge<Weight>& edge) { // перебираются все рёбра, по которым можно выйти из нач.верш
            if (edge.to == to)
                matches.append(edge);
        });
        return matches;
    }

    // все рёбра, по которым можно попасть в вершину id за один шаг
    MutableArraySequence<Edge<Weight>> incoming(VertexId id) const {
        const auto& incident = vertex(id).incident_edges;
        MutableArraySequence<Edge<Weight>> matches; // сюда пишем подходящие рёбра
        for (int index = 0; index < incident.get_length(); ++index) {
            const auto& record = edge_record(incident.get(index));
            if (record.to == id) // ребро направлено в id
                matches.append(record);
            else if (kind_ == GraphKind::Undirected) // значит ребро в from => проверка на неорграф
                matches.append({record.id, record.to, id, record.weight});
        }
        return matches;
    }
private:
    int require_vertex_index(VertexId id) const { // тек позиция вершины по её id (код рачитывает на существование вершины)
        const int index = find_vertex(id);
        if (index == -1)
            throw std::out_of_range("Vertex ID is outside the graph"); // Нарушено правило графа: оба конца каждого ребра должны существовать
        return index;
    }

    int find_vertex(VertexId id) const {
        return graph_detail::find_id_index(vertex_count(), id, [this](int index) {
            return vertex_at(index).id;
        });
    }

    static bool valid_weight(Weight weight) {
        if constexpr (std::is_floating_point_v<Weight>) // проверка на тип double
            return std::isfinite(weight) && weight >= Weight{};
        return weight >= Weight{};
    }

    void append_edge(const Edge<Weight>& record, int from_index, int to_index) {
        const int index = edge_count(); // позиция под вершину (конец массива)
        edges_.resize(index + 1);
        try {
            auto& from = vertices_.get(from_index).incident_edges;//(получаем вершину по позиции -> список инц рёбер)
            from.append(record.id); // добавляем ребро в список инцедентных рёбер
            try {
                if (from_index != to_index) // не петля
                    vertices_.get(to_index).incident_edges.append(record.id);
            } catch (...) {
                from.remove_at(from.get_length() - 1);
                throw;
            }
        } catch (...) {
            edges_.resize(index);
            throw;
        }
        edges_.set(record, index);
    }

    int find_edge(EdgeId id) const {
        return graph_detail::find_id_index(edge_count(), id, [this](int index) {
            return edges_.get(index).id; // по этой лямбде возвращается id ребра
        });
    }

    int require_edge(EdgeId id) const { // позиция ребра в массиве рёбер
        const int index = find_edge(id);
        if (index == -1)
            throw std::out_of_range("Edge ID is outside the graph"); // граф хранит ссылку на отсутствующую запись => критично
        return index;
    }

protected:
    const Edge<Weight>& edge_record(EdgeId id) const { // находит ребро по индексу в общем массиве рёбер графа и возвр коснт ссылку на него
        return edges_.get(require_edge(id));
    }

private:
    static int find_incident_edge(const MutableArraySequence<EdgeId>& incident, EdgeId id) {
        for (int index = 0; index < incident.get_length(); ++index) {
            if (incident.get(index) == id)
                return index;
        }
        throw std::logic_error("Missing incident edge ID");
    }

    void replace_contents(Graph& other) noexcept {
        vertices_.swap(other.vertices_);
        edges_.swap(other.edges_);
    }

    DynamicArray<Vertex<T>> vertices_;
    DynamicArray<Edge<Weight>> edges_{0};
    const GraphKind kind_; // Тип графа.
    VertexId next_vertex_id_;
    EdgeId next_edge_id_ = 1;
};

template<class Weight, class T = int>
class DirectedGraph final : public Graph<Weight, T> {
public:
    explicit DirectedGraph(int count) : Graph<Weight, T>(count, GraphKind::Directed) {}

    Option<int> in_degree(VertexId id) const {
        const auto position = this->vertex_index(id);
        if (!position.has_value())
            return {};
        const auto& incident = this->vertex_at(position.get_value()).incident_edges;
        int result = 0;
        for (int index = 0; index < incident.get_length(); ++index) {
            if (this->edge_record(incident.get(index)).to == id)
                ++result;
        }
        return result;
    }

    Option<int> out_degree(VertexId id) const {
        const auto position = this->vertex_index(id);
        if (!position.has_value())
            return {};
        int result = 0;
        this->for_each_outgoing_at(position.get_value(), [&](const Edge<Weight>&) { ++result; });
        return result;
    }
};

template<class Weight, class T = int>
class UndirectedGraph final : public Graph<Weight, T> {
public:
    explicit UndirectedGraph(int count) : Graph<Weight, T>(count, GraphKind::Undirected) {}

    // т.к. дуги дают +2, то даже если переполнения в рёбрах нет, дуги могу его сделать => long long
    Option<long long> degree(VertexId id) const {
        const auto position = this->vertex_index(id);
        if (!position.has_value())
            return {};
        long long result = 0;
        this->for_each_outgoing_at(position.get_value(), [&](const Edge<Weight>& edge) {
            result += edge.to == id ? 2 : 1;
        });
        return result;
    }
};

template<class Weight, class T = int>
std::unique_ptr<Graph<Weight, T>> make_graph(int count, GraphKind kind) {
    if (kind == GraphKind::Directed)
        return std::make_unique<DirectedGraph<Weight, T>>(count);
    return std::make_unique<UndirectedGraph<Weight, T>>(count);
}
