// Реализация шаблона Option. Подключается в конце option.hpp.

template <class T>
Option<T>::Option() : has_value_(false), value_() {}

template <class T>
Option<T>::Option(const T& val) : has_value_(true), value_(val) {}

template <class T>
bool Option<T>::has_value() const { return has_value_; } // Проверяет, есть ли значение.

template <class T>
const T& Option<T>::get_value() const {
    if (!has_value_)
        throw std::runtime_error("Option value is required");

    return value_;
}
