#include <gtest/gtest.h>

#include "LR2/dynamicArray.hpp"
#include "LR2/mutableArraySequence.hpp"

TEST(Lr2Containers, DynamicArrayKeepsValuesWhenItGrows)
{
    DynamicArray<int> values(1);
    values.set(42, 0);

    values.resize(8);

    EXPECT_EQ(values.get_size(), 8);
    EXPECT_EQ(values.get(0), 42);
}

TEST(Lr2Containers, MutableArraySequenceKeepsAppendOrder)
{
    MutableArraySequence<int> values;
    values.append(3);
    values.append(1);
    values.append(4);

    ASSERT_EQ(values.get_length(), 3);
    EXPECT_EQ(values.get(0), 3);
    EXPECT_EQ(values.get(1), 1);
    EXPECT_EQ(values.get(2), 4);
}
