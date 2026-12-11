#ifndef LABA2_MUTABLEARRAYSEQUENCE_H
#define LABA2_MUTABLEARRAYSEQUENCE_H

#include "arraySequence.hpp"

template<class T>
class MutableArraySequence : public ArraySequence<T> {

public:

    MutableArraySequence(const T *items, int count);
    MutableArraySequence();
    MutableArraySequence(const MutableArraySequence &other);
    MutableArraySequence& operator=(const MutableArraySequence &other) = default;

    Sequence<T>* instance() override;
    Sequence<T>* create_empty_sequence() const override;
};

#include "mutableArraySequence.tpp"

#endif // Конец защиты от повторного включения LABA2_MUTABLEARRAYSEQUENCE_H
