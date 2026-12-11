#pragma once

#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <stdexcept>
#include <type_traits>

#include "graph/graph.hpp"
#include "ui/dictionary/hash_table.hpp" // хеш-таблица из ЛР2

enum class GraphTopology { // форма графа
    Random,
    Grid, // решётка
    Tree // случ дерево
};

enum class GenerationStatus {
    Success, InvalidVertexCount, InvalidWeights, InvalidEdgeCount, InvalidColumns, TooManyEdges,
    TooLarge // граф больше практических пределов ниже (иначе не хватит памяти)
};

// Практические пределы генератора: защита от запросов, для которых не хватит памяти.
constexpr int max_generated_vertices = 1'000'000;
constexpr int max_generated_edges = 10'000'000;

template<class Weight = double>
struct GenerationResult {
    GenerationStatus status;
    std::unique_ptr<Graph<Weight>> graph;
};

// Диапазон весов задаётся числами double для любого типа веса.
// Для целого типа веса границы должны быть целыми, вес выбирается из [min_weight, max_weight] включительно.
// Для вещественного — из [min_weight, max_weight).

// все параметры запроса
struct GraphGenerationConfig {
    GraphTopology topology = GraphTopology::Random;
    GraphKind kind = GraphKind::Undirected;
    int vertices = 0;
    int random_edges = 0;
    int grid_columns = 1;
    double min_weight = 1.0;
    double max_weight = 1.0;
    long long seed = 0;
};

namespace graph_generator_detail { // нужна для Random

// Номер ребра среди всех возможных. Для 10^6 вершин их около 10^12 — в int не помещается, поэтому long long.
using Rank = long long;

inline Rank possible_edges(int vertices, GraphKind kind); // сколько рёбер возможно

// Множество уже выбранных номеров рёбер — хеш-таблица из ЛР2 (ключ — номер ребра, значение не используется).
using RankSet = HashTable<Rank, bool>;

struct VertexPair {
    int from;
    int to;
};

inline Rank undirected_prefix(int vertex);

inline VertexPair endpoints(Rank rank, int vertices, GraphKind kind);

template<class AddEdge>
void add_random_edges(const GraphGenerationConfig& config, std::mt19937_64& random, AddEdge add_edge);

// Помещаются ли границы весов в тип Weight
template<class Weight>
bool weights_fit(const GraphGenerationConfig& config);

// Случайный вес из диапазона конфигурации
template<class Weight>
class WeightSource{
public:
    WeightSource(const GraphGenerationConfig& config, long long seed);

    Weight next();

private:
    std::mt19937_64 random_;
    Weight min_;
    Weight max_;
};

template<class Weight>
GenerationStatus validate(const GraphGenerationConfig& config);

} // Пространство имён graph_generator_detail

// Сколько случайных рёбер можно запросить: не больше числа пар вершин и не больше предела генератора.
inline int max_random_edges(int vertices, GraphKind kind);

// Weight — тип веса рёбер (по умолчанию double, можно целый: int, long long и т.д.).
template<class Weight = double>
GenerationResult<Weight> generate_graph(const GraphGenerationConfig& config);

#include "graph_generator.tpp"
