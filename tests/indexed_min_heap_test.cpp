#include <gtest/gtest.h>
#include "algorithms/indexed_min_heap.hpp"

using dijkstra_detail::IndexedMinHeap;

TEST(IndexedMinHeap, ExtractsByPriorityAndBreaksTiesByVertex) {
    IndexedMinHeap<int> heap(6);
    heap.push(4, 8);
    heap.push(5, 2);
    heap.push(1, 2);
    heap.push(0, 5);
    heap.push(2, 1);
    heap.push(3, 6);

    for (int vertex : {2, 1, 5, 0, 3, 4}) {
        EXPECT_TRUE(heap.contains(vertex));
        EXPECT_EQ(heap.pop_min(), vertex);
        EXPECT_FALSE(heap.contains(vertex));
    }
    EXPECT_TRUE(heap.empty());
}

TEST(IndexedMinHeap, UpdatesPositionsAfterSwapsAndExtraction) {
    IndexedMinHeap<int> heap(5);
    heap.push(0, 10);
    heap.push(1, 20);
    heap.push(2, 30);
    heap.push(3, 40);
    heap.push(4, 50);
    heap.decrease_key(4, 2);
    heap.decrease_key(1, 4);
    EXPECT_EQ(heap.pop_min(), 4);
    heap.decrease_key(3, 3);
    EXPECT_EQ(heap.pop_min(), 3);
    EXPECT_EQ(heap.pop_min(), 1);
    heap.push(4, 7);
    EXPECT_EQ(heap.pop_min(), 4);
    EXPECT_EQ(heap.pop_min(), 0);
    EXPECT_EQ(heap.pop_min(), 2);
    EXPECT_TRUE(heap.empty());
}

TEST(IndexedMinHeap, RejectsInvalidOperations) {
    IndexedMinHeap<int> heap(1);
    EXPECT_THROW(heap.pop_min(), std::out_of_range);
    EXPECT_THROW(heap.push(1, 0), std::out_of_range);
    EXPECT_THROW(heap.decrease_key(0, 0), std::invalid_argument);
    heap.push(0, 2);
    EXPECT_THROW(heap.push(0, 1), std::invalid_argument);
    EXPECT_THROW(heap.decrease_key(0, 3), std::invalid_argument);
    EXPECT_EQ(heap.pop_min(), 0);
}
