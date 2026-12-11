#ifndef LABA2_DYNAMICARRAY_H
#define LABA2_DYNAMICARRAY_H

#include <limits>
#include <memory>
#include <stdexcept>
#include "i_enumerator.hpp"

template <class T>
class DynamicArray {
private:
    T *data;
    int size;
    int capacity;

public:
    // Конструкторы
    DynamicArray(const T *items, int count);
    explicit DynamicArray(int size);
    DynamicArray(const DynamicArray<T>& dynamicArray);

    // Оператор присваивания копирует содержимое массива по правилу трёх.
    DynamicArray<T>& operator=(const DynamicArray<T>& other);

    // Деструктор
    ~DynamicArray();

    // Доступ к элементам и размеру массива
    T& get(int index);
    const T& get(int index) const;
    int get_size() const;
    int get_capacity() const;

    // Операции изменения
    void set(const T& value, int index);
    void resize(int newSize);
    void swap(DynamicArray<T>& other) noexcept;

    // Итератор
    // Итератор становится недействительным, если resize перераспределяет память.
    class ArrayEnumerator : public IEnumerator<T> {

    public:
        ArrayEnumerator(const DynamicArray<T> *arr);

        bool has_more_elements() override;

        const T& next() override;

    private:
        const T* current;
        const T* end;
    };

};

#include "dynamicArray.tpp"

#endif // Конец защиты от повторного включения LABA2_DYNAMICARRAY_H
