// Реализация шаблона IIterator. Подключается в конце i_iterator.hpp.

template<class T>
bool IIterator<T>::try_get_current_item(T& element) const {
    if (!has_next())
        return false;
    element = get_current_item();
    return true;
}
