#pragma once

#include "algorithms/dijkstra_heap.h"
#include "algorithms/dijkstra_scan.h"

enum class DijkstraMethod { Scan, Heap };

template<class Weight, class T>
ShortestPaths<Weight> dijkstra(const Graph<Weight, T>& graph, int source, DijkstraMethod method)
{
    return method == DijkstraMethod::Scan
        ? dijkstra_scan(graph, source)
        : dijkstra_heap(graph, source);
}
