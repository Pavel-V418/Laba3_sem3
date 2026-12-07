#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <utility>
#include <stdexcept>

#include "graph/graph.h"

enum class GraphTopology { Random, Grid, Tree };

enum class GenerationStatus { Success, InvalidVertexCount, InvalidWeights, InvalidEdgeCount, InvalidColumns, TooManyEdges };

struct GenerationResult {
    GenerationStatus status;
    std::unique_ptr<Graph<double>> graph;
};

struct GraphGenerationConfig {
    GraphTopology topology = GraphTopology::Random;
    GraphKind kind = GraphKind::Undirected;
    int vertices = 0;
    int random_edges = 0;
    int grid_columns = 1;
    double min_weight = 1.0;
    double max_weight = 1.0;
    std::uint64_t seed = 0;
};

namespace graph_generator_detail {

using Rank = std::uint64_t;

inline Rank possible_edges(int vertices, GraphKind kind)
{
    if (vertices < 2)
        return 0;
    const Rank ordered_pairs = static_cast<Rank>(vertices) * (vertices - 1);
    return kind == GraphKind::Directed ? ordered_pairs : ordered_pairs / 2;
}

// Храним выбранные номера рёбер в хеш-таблице. На каждую занятую ячейку предусмотрена хотя бы одна свободная.
class RankSet {
public:
    explicit RankSet(Rank count)
        : capacity_(static_cast<std::size_t>(2 * count + 1)),
          slots_(std::make_unique<Rank[]>(capacity_)) {}

    bool insert(Rank rank)
    {
        auto& slot = slots_[position(rank)];
        if (slot != 0)
            return false;
        slot = rank + 1; // Ноль обозначает свободную ячейку.
        return true;
    }

    bool contains(Rank rank) const { return slots_[position(rank)] != 0; }

private:
    std::size_t position(Rank rank) const
    {
        Rank hash = rank;
        hash = (hash ^ (hash >> 30)) * 0xbf58476d1ce4e5b9ULL;
        hash = (hash ^ (hash >> 27)) * 0x94d049bb133111ebULL;
        hash ^= hash >> 31;
        auto slot = static_cast<std::size_t>(hash % capacity_);
        while (slots_[slot] != 0 && slots_[slot] != rank + 1)
            slot = (slot + 1 == capacity_) ? 0 : slot + 1;
        return slot;
    }

    std::size_t capacity_;
    std::unique_ptr<Rank[]> slots_;
};

struct VertexPair {
    int from;
    int to;
};

inline Rank undirected_prefix(int vertex)
{
    return static_cast<Rank>(vertex) * (vertex - 1) / 2;
}

inline VertexPair endpoints(Rank rank, int vertices, GraphKind kind)
{
    if (kind == GraphKind::Directed)
    {
        const auto width = static_cast<Rank>(vertices - 1);
        const int from = static_cast<int>(rank / width);
        const int offset = static_cast<int>(rank % width);
        // В каждой строке пропускаем ребро из вершины в неё же.
        return {from, offset < from ? offset : offset + 1};
    }

    // Номера неориентированных рёбер сгруппированы по большему номеру вершины.
    int low = 1;
    int high = vertices;
    while (high - low > 1)
    {
        const int middle = low + (high - low) / 2;
        if (undirected_prefix(middle) <= rank)
            low = middle;
        else
            high = middle;
    }
    return {static_cast<int>(rank - undirected_prefix(low)), low};
}

template<class AddEdge>
void add_random_edges(const GraphGenerationConfig& config, std::mt19937_64& random, AddEdge add_edge)
{
    const Rank population = possible_edges(config.vertices, config.kind);
    const Rank requested = static_cast<Rank>(config.random_edges);
    const bool sample_exclusions = requested > population / 2;
    const Rank sample_size = sample_exclusions ? population - requested : requested;
    RankSet sample(sample_size);

    // Алгоритм Флойда выбирает ровно sample_size различных номеров рёбер.
    for (Rank last = population - sample_size; last < population; ++last)
    {
        Rank selected = std::uniform_int_distribution<Rank>(0, last)(random);
        if (!sample.insert(selected))
        {
            selected = last;
            sample.insert(selected);
        }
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
            if (!sample.contains(rank))
            {
                const auto pair = endpoints(rank, config.vertices, config.kind);
                add_edge(pair.from, pair.to);
            }
        }
    }
}

inline GenerationStatus validate(const GraphGenerationConfig& config)
{
    if (config.vertices < 0)
        return GenerationStatus::InvalidVertexCount;
    if (!std::isfinite(config.min_weight) || !std::isfinite(config.max_weight) ||
        config.min_weight < 0.0 || config.min_weight > config.max_weight)
        return GenerationStatus::InvalidWeights;

    if (config.topology == GraphTopology::Random)
    {
        if (config.random_edges == std::numeric_limits<int>::max())
            return GenerationStatus::TooManyEdges;
        if (config.random_edges < 0 ||
            static_cast<Rank>(config.random_edges) > possible_edges(config.vertices, config.kind))
            return GenerationStatus::InvalidEdgeCount;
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

inline int max_random_edges(int vertices, GraphKind kind)
{
    const auto count = graph_generator_detail::possible_edges(vertices, kind);
    const int limit = std::numeric_limits<EdgeId>::max() - 1;
    return count > static_cast<graph_generator_detail::Rank>(limit) ? limit : static_cast<int>(count);
}

inline GenerationResult generate_graph(const GraphGenerationConfig& config)
{
    const auto status = graph_generator_detail::validate(config);
    if (status != GenerationStatus::Success)
        return {status, nullptr};
    auto graph = std::make_unique<Graph<double>>(config.vertices, config.kind);
    std::mt19937_64 topology_random(config.seed);
    std::mt19937_64 weight_random(config.seed ^ 0x9e3779b97f4a7c15ULL);
    std::uniform_real_distribution<double> weights(config.min_weight, config.max_weight);
    const auto add_edge = [&](int from, int to) {
        const double weight = config.min_weight == config.max_weight
            ? config.min_weight : weights(weight_random);
        if (graph->add_edge(from, to, weight).status != EdgeEditStatus::Success)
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
