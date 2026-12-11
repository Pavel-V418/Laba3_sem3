#pragma once

#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>

#include "LR2/option.hpp"
#include "LR2/dynamicArray.hpp"
#include "LR2/mutableArraySequence.hpp"

// Вид графа. Используется только снаружи (меню, генератор, make_graph)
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

template<class IdAt> // функция чтения id позиции, которую мы подставляем в поиск (зависит от того, что мы ищем)
int find_id_index(int size, int id, IdAt id_at);

}

template<class Weight, class T = int>
class Graph {
    // Тип веса проверяется при компиляции. Разрешены целые типы и типы с плавающей точкой, кроме bool.
    static_assert(std::is_arithmetic_v<Weight> && !std::is_same_v<Weight, bool>,
                  "Graph weights must be integers or floating-point numbers");

protected:
    explicit Graph(int vertex_count);

    Graph(const Graph&) = default; // Контейнеры самостоятельно копируют своё содержимое.

    Graph& operator=(const Graph& other);

public:
    virtual ~Graph() = default;

    int vertex_count() const;
    int edge_count() const;
    virtual GraphKind kind() const = 0;

    // Вершины
    bool has_vertex(VertexId id) const;

    // вершина по id (копия). Если такой вершины нет — пустой Option.
    Option<Vertex<T>> vertex(VertexId id) const;

    // вершина по позиции в массиве
    const Vertex<T>& vertex_at(int index) const;

    const DynamicArray<Vertex<T>>& vertices() const;

    Option<int> vertex_index(VertexId id) const;

    VertexId add_vertex(const T& data = T{});

    // false, если такой вершины нет
    bool set_vertex_data(VertexId id, const T& data);

    // Удаляем вершину и все её рёбра
    bool remove_vertex(VertexId id);

    void clear();

    // Рёбра
    const DynamicArray<Edge<Weight>>& edges() const;

    Option<Edge<Weight>> edge(EdgeId id) const;

    bool has_edge(VertexId from, VertexId to) const;

    // все рёбра между from и to вершинами. Если одной из вершин нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> edges_between(VertexId from, VertexId to) const;

    // Кратные рёбра сохраняются. Петля записывается в список рёбер вершины один раз.
    AddEdgeResult add_edge(VertexId from, VertexId to, Weight weight);

    EdgeEditStatus set_edge_weight(EdgeId id, Weight weight);

    bool remove_edge(EdgeId id);

    // ---------- Обход соседей вершины ----------
    // Возврат посл-ти рёбер, по которым можно выйти из данной вершины. Если вершины нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> outgoing(VertexId id) const;

    MutableArraySequence<Edge<Weight>> outgoing_at(int index) const;

    // перебрать все рёбра по которым можно выйти из вершины и для каждого сделать действие visit
    template<class Visit>
    void for_each_outgoing_at(int index, Visit visit) const;

    // перебрать все рёбра, по которым можно войти в вершину, и для каждого сделать действие visit.
    template<class Visit>
    void for_each_incoming_at(int index, Visit visit) const;

    // все рёбра, по которым можно попасть в вершину id за один шаг. Если вершины нет — пустой Option.
    Option<MutableArraySequence<Edge<Weight>>> incoming(VertexId id) const;

protected:
    // at - id вершины, в которой стоим.
    // True - можно выйти из at и тогда out заполнен. False - нельзя и out не трогаем
    virtual bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const = 0;

    static Edge<Weight> reversed(const Edge<Weight>& record);

    const Edge<Weight>& edge_record(EdgeId id) const; // находит ребро по id в общем массиве рёбер графа и возвращает const-ссылку на него

private:
    int find_vertex(VertexId id) const; // там, где отсутствие вершины - нормальная ситуация

    int require_vertex_index(VertexId id) const; // вершина обязана быть (remove_edge)

    // То же, что require_vertex_index, но для отдельного массива вершин (нужно при пересборке в remove_vertex)
    static int require_index_in(const DynamicArray<Vertex<T>>& vertices, VertexId id);

    // Поиск рёбер
    int find_edge(EdgeId id) const;

    int require_edge(EdgeId id) const; // позиция ребра в массиве рёбер

    static int find_incident_edge(const MutableArraySequence<EdgeId>& incident, EdgeId id);

    // Изменение хранилища
    static bool valid_weight(Weight weight);

    void append_edge(const Edge<Weight>& record, int from_index, int to_index);

    static void append_edge_to(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges,
                               const Edge<Weight>& record, int from_index, int to_index); // принимает массивы параметрами

    void replace_contents(DynamicArray<Vertex<T>>& vertices, DynamicArray<Edge<Weight>>& edges) noexcept;

    // Данные
    DynamicArray<Vertex<T>> vertices_;
    DynamicArray<Edge<Weight>> edges_{0};
    VertexId next_vertex_id_;
    EdgeId next_edge_id_ = 1;
};

template<class Weight, class T = int>
class DirectedGraph final : public Graph<Weight, T> {
public:
    explicit DirectedGraph(int count);

    GraphKind kind() const override;

    Option<int> in_degree(VertexId id) const; // сколько дуг входит в вершину (+степень)

    Option<int> out_degree(VertexId id) const; // сколько дуг выходит из вершины (- степень)

private:
    // Дуга ведёт только из своего начала
    bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const override;
};

template<class Weight, class T = int>
class UndirectedGraph final : public Graph<Weight, T> {
public:
    explicit UndirectedGraph(int count);

    GraphKind kind() const override;

    // т.к. петли дают +2, то даже если переполнения в рёбрах нет, дуги могут его сделать => long long
    Option<long long> degree(VertexId id) const;

private:
    // По ребру можно пройти в обе стороны: если at — его конец, разворачиваем ребро так, чтобы оно начиналось в at.
    bool orient(const Edge<Weight>& record, VertexId at, Edge<Weight>& out) const override;
};

namespace graph_detail {

// Позиция в массиве вершин, в которую ведёт ребро графа
// Используется алгоритмами, которые работают с позициями вершин (Дейкстра, раскраска)
template<class Weight, class T>
int target_index(const Graph<Weight, T>& graph, const Edge<Weight>& edge);

} // Пространство имён graph_detail

template<class Weight, class T = int>
std::unique_ptr<Graph<Weight, T>> make_graph(int count, GraphKind kind);

#include "graph.tpp"
