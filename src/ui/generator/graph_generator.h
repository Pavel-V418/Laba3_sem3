#pragma once

#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <stdexcept>
#include <type_traits>

#include "graph/graph.h"
#include "ui/dictionary/hash_table.h" // хеш-таблица из ЛР2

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

inline Rank possible_edges(int vertices, GraphKind kind){ // сколько рёбер возможно
    if (vertices < 2)
        return 0;
    const Rank ordered_pairs = static_cast<Rank>(vertices) * (vertices - 1);
    return kind == GraphKind::Directed ? ordered_pairs : ordered_pairs / 2;
}

// Множество уже выбранных номеров рёбер — хеш-таблица из ЛР2 (ключ — номер ребра, значение не используется).
using RankSet = HashTable<Rank, bool>;

struct VertexPair {
    int from;
    int to;
};

inline Rank undirected_prefix(int vertex){
    return static_cast<Rank>(vertex) * (vertex - 1) / 2;
}

inline VertexPair endpoints(Rank rank, int vertices, GraphKind kind){
    if (kind == GraphKind::Directed){
        const auto width = static_cast<Rank>(vertices - 1);
        const int from = static_cast<int>(rank / width);
        const int offset = static_cast<int>(rank % width);
        // В каждой строке пропускаем ребро из вершины в неё же.
        return {from, offset < from ? offset : offset + 1};
    }

    // Номера неориентированных рёбер сгруппированы по большему номеру вершины.
    int low = 1;
    int high = vertices;
    while (high - low > 1){
        const int middle = low + (high - low) / 2;
        if (undirected_prefix(middle) <= rank)
            low = middle;
        else
            high = middle;
    }
    return {static_cast<int>(rank - undirected_prefix(low)), low};
}

template<class AddEdge>
void add_random_edges(const GraphGenerationConfig& config, std::mt19937_64& random, AddEdge add_edge){
    const Rank population = possible_edges(config.vertices, config.kind);
    const Rank requested = static_cast<Rank>(config.random_edges);
    const bool sample_exclusions = requested > population / 2;
    const Rank sample_size = sample_exclusions ? population - requested : requested;
    // Ёмкость сразу больше числа элементов: таблица не будет расширяться по ходу выбора
    RankSet sample(static_cast<int>(sample_size) + 1);

    // Алгоритм Флойда выбирает ровно sample_size различных номеров рёбер.
    for (Rank last = population - sample_size; last < population; ++last)
    {
        Rank selected = std::uniform_int_distribution<Rank>(0, last)(random);
        if (sample.contains_key(selected)) // такой номер уже выбран — берём last (его точно ещё нет)
            selected = last;
        sample.add(selected, true);
        if (!sample_exclusions)
        {
            const auto pair = endpoints(selected, config.vertices, config.kind);
            add_edge(pair.from, pair.to);
        }
    }

    if (sample_exclusions)
    {
        for (Rank rank = 0; rank < population; ++rank)
        {
            if (!sample.contains_key(rank))
            {
                const auto pair = endpoints(rank, config.vertices, config.kind);
                add_edge(pair.from, pair.to);
            }
        }
    }
}

// Помещаются ли границы весов в тип Weight
template<class Weight>
bool weights_fit(const GraphGenerationConfig& config)
{
    if constexpr (std::is_integral_v<Weight>) {
        // 2^digits — первое значение, которое уже не помещается в Weight (степень двойки в double точна).
        const double limit = std::ldexp(1.0, std::numeric_limits<Weight>::digits);
        return std::floor(config.min_weight) == config.min_weight
            && std::floor(config.max_weight) == config.max_weight
            && config.max_weight < limit;
    } else {
        return config.max_weight <= static_cast<double>(std::numeric_limits<Weight>::max());
    }
}

// Случайный вес из диапазона конфигурации
template<class Weight>
class WeightSource {
public:
    WeightSource(const GraphGenerationConfig& config, long long seed)
        : random_(seed),
          min_(static_cast<Weight>(config.min_weight)),
          max_(static_cast<Weight>(config.max_weight)) {}

    Weight next()
    {
        if (min_ == max_)
            return min_;
        if constexpr (std::is_integral_v<Weight>) {
            // uniform_int_distribution не принимает char-типы, поэтому берём unsigned long long (веса неотрицательны).
            using Wide = unsigned long long;
            return static_cast<Weight>(std::uniform_int_distribution<Wide>(
                static_cast<Wide>(min_), static_cast<Wide>(max_))(random_));
        } else {
            return std::uniform_real_distribution<Weight>(min_, max_)(random_);
        }
    }

private:
    std::mt19937_64 random_;
    Weight min_;
    Weight max_;
};

template<class Weight>
GenerationStatus validate(const GraphGenerationConfig& config)
{
    if (config.vertices < 0)
        return GenerationStatus::InvalidVertexCount;
    if (config.vertices > max_generated_vertices)
        return GenerationStatus::TooLarge;
    if (!std::isfinite(config.min_weight) || !std::isfinite(config.max_weight) ||
        config.min_weight < 0.0 || config.min_weight > config.max_weight ||
        !weights_fit<Weight>(config))
        return GenerationStatus::InvalidWeights;

    if (config.topology == GraphTopology::Random)
    {
        if (config.random_edges == std::numeric_limits<int>::max())
            return GenerationStatus::TooManyEdges;
        if (config.random_edges < 0 ||
            static_cast<Rank>(config.random_edges) > possible_edges(config.vertices, config.kind))
            return GenerationStatus::InvalidEdgeCount;
        if (config.random_edges > max_generated_edges)
            return GenerationStatus::TooLarge;
    }
    if (config.topology == GraphTopology::Grid)
    {
        const int max_columns = config.vertices == 0 ? 1 : config.vertices;
        if (config.grid_columns < 1 || config.grid_columns > max_columns)
            return GenerationStatus::InvalidColumns;

        if (config.vertices > 0)
        {
            const int rows = 1 + (config.vertices - 1) / config.grid_columns;
            const auto horizontal = static_cast<Rank>(config.vertices - rows);
            const auto vertical = static_cast<Rank>(config.vertices - config.grid_columns);
            if (horizontal + vertical >= static_cast<Rank>(std::numeric_limits<int>::max()))
                return GenerationStatus::TooManyEdges;
        }
    }
    return GenerationStatus::Success;
}

} // Пространство имён graph_generator_detail

// Сколько случайных рёбер можно запросить: не больше числа пар вершин и не больше предела генератора.
inline int max_random_edges(int vertices, GraphKind kind)
{
    const auto count = graph_generator_detail::possible_edges(vertices, kind);
    const int limit = max_generated_edges;
    return count > static_cast<graph_generator_detail::Rank>(limit) ? limit : static_cast<int>(count);
}

// Weight — тип веса рёбер (по умолчанию double, можно целый: int, long long и т.д.).
template<class Weight = double>
GenerationResult<Weight> generate_graph(const GraphGenerationConfig& config)
{
    const auto status = graph_generator_detail::validate<Weight>(config);
    if (status != GenerationStatus::Success)
        return {status, nullptr};
    auto graph = make_graph<Weight>(config.vertices, config.kind);
    std::mt19937_64 topology_random(config.seed);
    graph_generator_detail::WeightSource<Weight> weights(config, config.seed ^ 0x9e3779b97f4a7c15ULL);
    const auto add_edge = [&](int from, int to) {
        if (graph->add_edge(from, to, weights.next()).status != EdgeEditStatus::Success)
            throw std::logic_error("Generator produced an invalid edge");
    };

    switch (config.topology)
    {
        case GraphTopology::Random:
            graph_generator_detail::add_random_edges(config, topology_random, add_edge);
            break;
        case GraphTopology::Grid:
            for (int vertex = 0; vertex < config.vertices; ++vertex)
            {
                if (vertex % config.grid_columns != config.grid_columns - 1 &&
                    vertex < config.vertices - 1)
                    add_edge(vertex, vertex + 1);
                if (vertex < config.vertices - config.grid_columns)
                    add_edge(vertex, vertex + config.grid_columns);
            }
            break;
        case GraphTopology::Tree:
            for (int vertex = 1; vertex < config.vertices; ++vertex)
            {
                const int parent = std::uniform_int_distribution<int>(0, vertex - 1)(topology_random);
                add_edge(parent, vertex);
            }
            break;
    }
    return {GenerationStatus::Success, std::move(graph)};
}
