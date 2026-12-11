#pragma once

template<class TKey, class TValue>
struct Pair {
    TKey key;
    TValue value;

    Pair();
    Pair(const TKey& key, const TValue& value);

    bool operator==(const Pair& other) const;

    bool operator!=(const Pair& other) const;

};

#include "pair.tpp"
