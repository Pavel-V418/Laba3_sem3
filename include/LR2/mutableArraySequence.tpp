// Реализация шаблона MutableArraySequence. Подключается в конце mutableArraySequence.hpp.

template<class T>
MutableArraySequence<T>::MutableArraySequence()
    : ArraySequence<T>() {}

template<class T>
MutableArraySequence<T>::MutableArraySequence(const T *items, int count)
    : ArraySequence<T>(items, count) {}

template<class T>
MutableArraySequence<T>::MutableArraySequence(const MutableArraySequence<T> &other)
    : ArraySequence<T>(other) {}

template<class T>
Sequence<T>* MutableArraySequence<T>::instance() {
    return this;
}

template<class T>
Sequence<T>* MutableArraySequence<T>::create_empty_sequence() const {
    return new MutableArraySequence<T>();
}
