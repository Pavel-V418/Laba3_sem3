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

// Вид графа. Используется только снаружи (меню, генератор, make_graph).
// Сам граф своё поведение по этому значению не выбирает: за это отвечают наследники.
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

struct AddEdgeResult { // получилось ли у add_edge добавить ребро и какой у него id
    EdgeEditStatus status; // не обязательно все возможные ситуации
    EdgeId id = 0;
};

namespace graph_detail { // в графе, в ShortestPaths, GraphColoring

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

// общая логика: хранение вершин и рёбер, добавление, удаление, обходы
// Отличие ор- и неорграфа - виртуальный метод orient()

template<class Weight, class T = int>
class Graph {
    // Тип веса проверяется при компиляции. Разрешены целые типы и типы с плавающей точкой, кроме bool.
    static_assert(std::is_arithmetic_v<Weight> && !std::is_same_v<Weight, bool>,
                  "Graph weights must be integers or floating-point numbers");

protected:
    explicit Graph(int vertex_count)
        : vertices_(vertex_count), next_vertex_id_(vertex_count) {
        for (int index = 0; index < vertex_count; ++index)
            vertices_.get(index).id = index;
    }

    Graph(const Graph&) = default; // Контейнеры самостоятельно копируют своё содержимое.

    Graph& operator=(const Graph& other) {
        if (this != &other) {
            DynamicArray<Vertex<T>> vertices(other.vertices_);
            DynamicArray<Edge<Weight>> edges(other.edges_);
            replace_contents(vertices, edges);
            next_vertex_id_ = other.next_vertex_id_;
            next_edge_id_ = other.next_edge_id_;
        }
        return *this;
    }

public:
    virtual ~Graph() = default;

    int vertex_count() const { return vertices_.get_size(); }
    int edge_count() const { return edges_.get_size(); }
    virtual GraphKind kind() const = 0;

    // Вершины
    bool has_vertex(VertexId id) const {
        return find_vertex(id) != -1;
    }

    // вершина по id (копия). Если такой вершины нет — пустой Option.
    Option<Vertex<T>> vertex(VertexId id) const {
        const int index = find_vertex(id);
        return index < 0 ? Option<Vertex<T>>{} : Option<Vertex<T>>{vertex_at(index)};
    }

    // вершина по позиции в массиве
    const Vertex<T>& vertex_at(int index) const {
        return vertices_.get(index);
    }

    const DynamicArray<Vertex<T>>& vertices() const { return vertices_; }

    Option<int> vertex_index(VertexId id) const {
        const int index = find_vertex(id);
        return index < 0 ? Option<int>{} : Option<int>{index};
    }

    VertexId add_vertex(const T& data = T{}) {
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

    // false, если такой вершины нет
    bool set_vertex_data(VertexId id, const T& data) {
        const int index = find_vertex(id);
        if (index < 0)
            return false;
        vertices_.get(index).data = data;
        return true;
    }

    // Удаляем вершину и все её рёбра
    bool remove_vertex(VertexId id) {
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

    void clear() {
        DynamicArray<Vertex<T>> vertices(0);
        DynamicArray<Edge<Weight>> edges(0);
        replace_contents(vertices, edges);
    }

    // Рёбра
    const DynamicArray<Edge<Weight>>& edges() const { return edges_; }

    Option<Edge<Weight>> edge(EdgeId id) const {
        const int index = find_edge(id);
        return index < 0 ? Option<Edge<Weight>>{} : Option<Edge<Weight>>{edges_.get(index)};
    }

    bool has_edge(VertexId from, VertexId to) const {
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

    // все рёбра между from и to вершинами. Если одной из вершин нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> edges_between(VertexId from, VertexId to) const {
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

    EdgeEditStatus set_edge_weight(EdgeId id, Weight weight) {
        const int index = find_edge(id);
        if (index < 0)
            return EdgeEditStatus::EdgeNotFound;
        if (!valid_weight(weight))
            return EdgeEditStatus::InvalidWeight;
        edges_.get(index).weight = weight;
        return EdgeEditStatus::Success;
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

    // ---------- Обход соседей вершины ----------
    // Возврат посл-ти рёбер, по которым можно выйти из данной вершины. Если вершины нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> outgoing(VertexId id) const {
        const int index = find_vertex(id);
        if (index < 0)
            return {};
        return outgoing_at(index);
    }

    MutableArraySequence<Edge<Weight>> outgoing_at(int index) const {
        MutableArraySequence<Edge<Weight>> matches;
        for_each_outgoing_at(index, [&](const Edge<Weight>& edge) { matches.append(edge); });
        return matches;
    }

    // перебрать все рёбра по которым можно выйти из вершины и для каждого сделать действие visit
    template<class Visit>
    void for_each_outgoing_at(int index, Visit visit) const {
        const auto& source = vertex_at(index); // выбранная вершина
        const auto& incident = source.incident_edges; // её инц рёбра
        for (int position = 0; position < incident.get_length(); ++position) {
            const auto& record = edge_record(incident.get(position)); // находим запись ребра в массиве рёбер
            Edge<Weight> oriented{};
            if (orient(record, source.id, oriented)) // решает наследник
                visit(oriented);
        }
    }

    // перебрать все рёбра, по которым можно войти в вершину, и для каждого сделать действие visit.
    // Войти в вершину по ребру = выйти из неё по развёрнутому ребру, поэтому используем тот же orient,
    // а найденное ребро разворачиваем обратно: в visit оно всегда заканчивается в этой вершине.
    template<class Visit>
    void for_each_incoming_at(int index, Visit visit) const {
        const auto& target = vertex_at(index); // выбранная вершина
        const auto& incident = target.incident_edges; // её инц рёбра
        for (int position = 0; position < incident.get_length(); ++position) {
            const auto& record = edge_record(incident.get(position));
            Edge<Weight> oriented{};
            if (orient(reversed(record), target.id, oriented)) // решает наследник
                visit(reversed(oriented));
        }
    }

    // все рёбра, по которым можно попасть в вершину id за один шаг. Если вершины нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> incoming(VertexId id) const {
        const int index = find_vertex(id);
        if (index < 0)
            return {};
        MutableArraySequence<Edge<Weight>> matches;
        for_each_incoming_at(index, [&](const Edge<Weight>& edge) { matches.append(edge); });
        return matches;
    }

protected:
    // at - id вершины, в которой стоим.
    // True - можно выйти из at и тогда out заполнен. False - нельзя и out не трогаем
    virtual bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const = 0;

    static Edge<Weight> reversed(const Edge<Weight>& record) {
        return {record.id, record.to, record.from, record.weight};
    }

    const Edge<Weight>& edge_record(EdgeId id) const { // находит ребро по id в общем массиве рёбер графа и возвращает const-ссылку на него
        return edges_.get(require_edge(id));
    }

private:
    int find_vertex(VertexId id) const { // там, где отсутствие вершины - нормальная ситуация
        return graph_detail::find_id_index(vertex_count(), id, [this](int index) {
            return vertex_at(index).id;
        });
    }

    int require_vertex_index(VertexId id) const { // вершина обязана быть (remove_edge)
        const int index = find_vertex(id);
        if (index == -1)
            throw std::logic_error("Vertex ID is outside the graph"); // Нарушено правило графа: оба конца каждого ребра должны существовать
        return index;
    }

    // То же, что require_vertex_index, но для отдельного массива вершин (нужно при пересборке в remove_vertex)
    static int require_index_in(const DynamicArray<Vertex<T>>& vertices, VertexId id) {
        const int index = graph_detail::find_id_index(vertices.get_size(), id, [&vertices](int position) {
            return vertices.get(position).id;
        });
        if (index == -1)
            throw std::logic_error("Vertex ID is outside the graph");
        return index;
    }

    // Поиск рёбер
    int find_edge(EdgeId id) const {
        return graph_detail::find_id_index(edge_count(), id, [this](int index) {
            return edges_.get(index).id; // по этой лямбде возвращается id ребра
        });
    }

    int require_edge(EdgeId id) const { // позиция ребра в массиве рёбер
        const int index = find_edge(id);
        if (index == -1)
            throw std::logic_error("Edge ID is outside the graph"); // граф хранит ссылку на отсутствующую запись => критично
        return index;
    }

    static int find_incident_edge(const MutableArraySequence<EdgeId>& incident, EdgeId id) {
        for (int index = 0; index < incident.get_length(); ++index) {
            if (incident.get(index) == id)
                return index;
        }
        throw std::logic_error("Missing incident edge ID");
    }

    // Изменение хранилища
    static bool valid_weight(Weight weight) {
        if constexpr (std::is_floating_point_v<Weight>) // проверка на тип double
            return std::isfinite(weight) && weight >= Weight{};
        return weight >= Weight{};
    }

    void append_edge(const Edge<Weight>& record, int from_index, int to_index) {
        append_edge_to(vertices_, edges_, record, from_index, to_index);
    }

    static void append_edge_to(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges,
                               const Edge<Weight>& record, int from_index, int to_index) { // принимает массивы параметрами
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

    void replace_contents(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges) noexcept {
        vertices_.swap(vertices);
        edges_.swap(edges);
    }

    // Данные
    DynamicArray<Vertex<T>> vertices_;
    DynamicArray<Edge<Weight>> edges_{0};
    VertexId next_vertex_id_;
    EdgeId next_edge_id_ = 1;
};

template<class Weight, class T = int>
class DirectedGraph final : public Graph<Weight, T> {
public:
    explicit DirectedGraph(int count) : Graph<Weight, T>(count) {}

    GraphKind kind() const override { return GraphKind::Directed; }

    Option<int> in_degree(VertexId id) const { // сколько дуг входит в вершину (+степень)
        const auto position = this->vertex_index(id);
        if (!position.has_value())
            return {};
        int result = 0;
        this->for_each_incoming_at(position.get_value(), [&](const Edge<Weight>&) { ++result; });
        return result;
    }

    Option<int> out_degree(VertexId id) const { // сколько дуг выходит из вершины (- степень)
        const auto position = this->vertex_index(id);
        if (!position.has_value())
            return {};
        int result = 0;
        this->for_each_outgoing_at(position.get_value(), [&](const Edge<Weight>&) { ++result; });
        return result;
    }

private:
    // Дуга ведёт только из своего начала
    bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const override {
        if (record.from != at) // стоим в конце дуги (->v). Из неё выйти нельзя
            return false;
        out = record;
        return true;
    }
};

template<class Weight, class T = int>
class UndirectedGraph final : public Graph<Weight, T> {
public:
    explicit UndirectedGraph(int count) : Graph<Weight, T>(count) {}

    GraphKind kind() const override { return GraphKind::Undirected; }

    // т.к. петли дают +2, то даже если переполнения в рёбрах нет, дуги могут его сделать => long long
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

private:
    // По ребру можно пройти в обе стороны: если at — его конец, разворачиваем ребро так, чтобы оно начиналось в at.
    bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const override {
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
};

namespace graph_detail {

// Позиция в массиве вершин, в которую ведёт ребро графа.
// Конец ребра графа всегда существует, поэтому Option здесь не может быть пустым.
// Используется алгоритмами, которые работают с позициями вершин (Дейкстра, раскраска).
template<class Weight, class T>
int target_index(const Graph<Weight, T>& graph, const Edge<Weight>& edge) {
    return graph.vertex_index(edge.to).get_value();
}

} // Пространство имён graph_detail

template<class Weight, class T = int>
std::unique_ptr<Graph<Weight, T>> make_graph(int count, GraphKind kind) {
    if (kind == GraphKind::Directed)
        return std::make_unique<DirectedGraph<Weight, T>>(count);
    return std::make_unique<UndirectedGraph<Weight, T>>(count);
}
