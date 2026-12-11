#ifndef LABA2_SEQUENCE_H
#define LABA2_SEQUENCE_H

#include "i_enumerable.hpp"
#include <stdexcept>
#include "option.hpp"

template <class T>
class Sequence : public IEnumerable<T> {

public:

    virtual ~Sequence() = default;

    virtual IEnumerator<T>* get_enumerator() const override = 0;

    virtual Sequence<T>* instance() = 0;
    virtual Sequence<T>* create_empty_sequence() const = 0;

    // Доступ к элементам
    virtual const T& get_first() const = 0;
    virtual const T& get_last() const = 0;
    virtual const T& get(int index) const = 0;

    virtual int get_length() const = 0;
    bool is_empty() const;

    // Получение элементов с результатом типа Option
    Option<T> try_get_first() const;
    Option<T> try_get_last() const;
    Option<T> try_get(int index) const;

    // Операции изменения
    Sequence<T>* append(const T& item);
    Sequence<T>* prepend(const T& item);
    Sequence<T>* insert_at(const T& item, int index);
    Sequence<T>* remove_at(int index);
    Sequence<T>* set(const T& item, int index);   // Замена элемента.

    // Эти операции сохраняют исходную последовательность.
    Sequence<T>* get_sub_sequence(int startIndex, int endIndex) const;
    Sequence<T>* concat(const Sequence<T> &list) const;

    // Преобразование, фильтрация и свёртка
    Sequence<T>* map(T(*func)(const T&)) const;
    Sequence<T>* where(bool(*pred)(const T&)) const;
    T reduce(T(*func)(const T&, const T&), const T& init_value) const;

    // Перегрузка операторов
    const T& operator[](int index) const;
    bool operator==(const Sequence<T> &other) const;
    Sequence<T>* operator+(const Sequence<T> &other) const;

protected:

    virtual void append_internal(const T& item) = 0;
    virtual void prepend_internal(const T& item) = 0;
    virtual void insert_at_internal(const T& item, int index) = 0;
    virtual void remove_at_internal(int index) = 0;
    virtual void set_internal(const T& item, int index) = 0;

};

#include "sequence.tpp"

#endif // Конец защиты от повторного включения LABA2_SEQUENCE_H
