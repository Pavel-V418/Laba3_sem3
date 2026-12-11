#ifndef LABA2_ARRAYSEQUENCE_H
#define LABA2_ARRAYSEQUENCE_H

#include "dynamicArray.hpp"
#include "sequence.hpp"

template <class T>
class ArraySequence : public Sequence<T> {

public:

    // Конструкторы
    ArraySequence(const T *items, int count);
    ArraySequence();
    ArraySequence(const ArraySequence<T> &arraySequence);

    // Оператор присваивания по правилу трёх.
    ArraySequence<T>& operator=(const ArraySequence<T> &other);

    // Деструктор
    ~ArraySequence() override;

    IEnumerator<T> *get_enumerator() const override;

    // Доступ к элементам
    const T& get_first() const override;
    const T& get_last() const override;
    const T& get(int index) const override;

    int get_length() const override;
    int get_capacity() const;

protected:
    // Операции изменения
    void append_internal(const T& item) override;
    void prepend_internal(const T& item) override;
    void insert_at_internal(const T& item, int index) override;
    void remove_at_internal(int index) override;
    void set_internal(const T& item, int index) override;

private:
    DynamicArray<T> *items;

};

#include "arraySequence.tpp"

#endif // Конец защиты от повторного включения LABA2_ARRAYSEQUENCE_H
