#ifndef LABA2_DYNAMICARRAY_H
#define LABA2_DYNAMICARRAY_H

#include <limits>
#include <memory>
#include <stdexcept>
#include "i_enumerator.h"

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
        ArrayEnumerator(const DynamicArray<T> *arr)
            : current(arr->data), // Указатель на первый элемент.
              end(arr->data + arr->get_size()) {} // Указатель на позицию после последнего элемента.

        bool has_more_elements() override {
            return current != end;
        }

        const T& next() override {
            if (!has_more_elements())
                throw std::out_of_range("ArrayEnumerator::next");

            return *current++; // Читаем текущий элемент и сдвигаем указатель.
        }

    private:
        const T* current;
        const T* end;
    };

};

template<class T>
DynamicArray<T>::DynamicArray(const T *items, int count) {
    if (count < 0)
        throw std::invalid_argument("Size cannot be negative");

    this->size = count;
    capacity = (count > 0) ? count : 1;

    std::unique_ptr<T[]> storage(new T[capacity]);

    for (int i = 0; i < size; i++)
        storage[i] = items[i];
    data = storage.release();
}

template<class T>
DynamicArray<T>::DynamicArray(int size) {
    if (size < 0)
        throw std::invalid_argument("Size cannot be negative");

    this->size = size;
    capacity = (size > 0) ? size : 1;

    data = new T[capacity];
}

template<class T>
DynamicArray<T>::DynamicArray(const DynamicArray<T>& dynamicArray) {
    this->size = dynamicArray.size;
    capacity = dynamicArray.capacity;

    std::unique_ptr<T[]> storage(new T[capacity]);

    for (int i = 0; i < size; i++)
        storage[i] = dynamicArray.data[i];
    data = storage.release();
}

template<class T>
DynamicArray<T>& DynamicArray<T>::operator=(const DynamicArray<T>& other) {
    if (this == &other)
        return *this;

    // Сначала копируем элементы, затем освобождаем старый массив.
    // Если выделение памяти или копирование завершится исключением, исходный массив сохранится.
    std::unique_ptr<T[]> newData(new T[other.capacity]);
    for (int i = 0; i < other.size; i++)
        newData[i] = other.data[i];

    delete[] data;
    data = newData.release();
    size = other.size;
    capacity = other.capacity;

    return *this;
}

template<class T>
DynamicArray<T>::~DynamicArray() {
    delete[] data;
}

template<class T>
T& DynamicArray<T>::get(int index) {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    return data[index];
}

template<class T>
const T& DynamicArray<T>::get(int index) const {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    return data[index];
}

template<class T>
int DynamicArray<T>::get_size() const {
    return size;
}

template<class T>
int DynamicArray<T>::get_capacity() const {
    return capacity;
}

template<class T>
void DynamicArray<T>::set(const T& value, int index) {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    data[index] = value;
}

template<class T>
void DynamicArray<T>::resize(int newSize) {
    if (newSize < 0)
        throw std::invalid_argument("Size cannot be negative");

    if (newSize <= capacity) {
        size = newSize;
        return;
    }

    int newCapacity = capacity;

    while (newCapacity < newSize) {
        if (newCapacity > std::numeric_limits<int>::max() / 2) {
            newCapacity = newSize;
            break;
        }
        newCapacity *= 2;
    }

    std::unique_ptr<T[]> newData(new T[newCapacity]);

    for (int i = 0; i < size; i++)
        newData[i] = data[i];

    delete[] data;
    data = newData.release();
    capacity = newCapacity;
    size = newSize;
}

template<class T>
void DynamicArray<T>::swap(DynamicArray<T>& other) noexcept {
    T* old_data = data;

    const int old_size = size;
    const int old_capacity = capacity;

    data = other.data;
    size = other.size;
    capacity = other.capacity;

    other.data = old_data;
    other.size = old_size;
    other.capacity = old_capacity;
}

#endif // Конец защиты от повторного включения LABA2_DYNAMICARRAY_H
