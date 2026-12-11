#ifndef LABA2_OPTION_H
#define LABA2_OPTION_H

#include <stdexcept>

template <class T>
class Option {

public:
    Option();
    Option(const T& val);

    bool has_value() const; // Проверяет, есть ли значение.

    const T& get_value() const;

private:
    bool has_value_;
    T value_; // Хранимое значение можно перезаписать.
};

#include "option.tpp"

#endif // Конец защиты от повторного включения LABA2_OPTION_H
