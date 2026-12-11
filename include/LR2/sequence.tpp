// Реализация шаблона Sequence. Подключается в конце sequence.hpp.

template<class T>
bool Sequence<T>::is_empty() const { return get_length() == 0; }

template<class T>
Sequence<T>* Sequence<T>::append(const T &item) {
    Sequence<T> *inst = instance();
    inst->append_internal(item);
    return inst;
}

template<class T>
Sequence<T>* Sequence<T>::prepend(const T& item) {
    Sequence<T> *inst = instance();
    inst->prepend_internal(item);
    return inst;
}

template<class T>
Sequence<T>* Sequence<T>::insert_at(const T& item, int index) {
    if (index < 0 || index > get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T> *inst = instance();
    inst->insert_at_internal(item, index);
    return inst;
}

template<class T>
Sequence<T>* Sequence<T>::remove_at(int index) {
    if (index < 0 || index >= get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T>* inst = instance();
    inst->remove_at_internal(index);
    return inst;
}

template<class T>
Sequence<T>* Sequence<T>::set(const T& item, int index) {
    if (index < 0 || index >= get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T>* inst = instance();
    inst->set_internal(item, index);
    return inst;
}

template<class T>
Sequence<T>* Sequence<T>::concat(const Sequence<T> &list) const {
    Sequence<T> *result = this->create_empty_sequence();

    auto it1 = this->get_enumerator();
    while (it1->has_more_elements())
        result->append_internal(it1->next());
    delete it1;

    auto it2 = list.get_enumerator();
    while (it2->has_more_elements())
        result->append_internal(it2->next());
    delete it2;

    return result;
}

template<class T>
Sequence<T>* Sequence<T>::get_sub_sequence(int startIndex, int endIndex) const {
    int length = this->get_length();

    if (startIndex < 0 || startIndex >= length || endIndex < 0 || endIndex >= length || startIndex > endIndex)
        throw std::out_of_range("Index out of range");

    Sequence<T> *subSequence = this->create_empty_sequence();

    auto it = this->get_enumerator();
    int index = 0;

    while (it->has_more_elements() && index <= endIndex) {
        const T& value = it->next();

        if (index >= startIndex)
            subSequence->append_internal(value);

        index++;
    }

    delete it;
    return subSequence;
}

template<class T>
Sequence<T>* Sequence<T>::map(T (*func)(const T&)) const {
    Sequence<T> *result = this->create_empty_sequence();

    auto it = this->get_enumerator();
    while (it->has_more_elements())
        result->append_internal(func(it->next()));

    delete it;
    return result;
}

template<class T>
Sequence<T>* Sequence<T>::where(bool (*pred)(const T&)) const {
    Sequence<T> *result = this->create_empty_sequence();

    auto it = this->get_enumerator();
    while (it->has_more_elements()) {
        const T& value = it->next();
        if (pred(value))
            result->append_internal(value);
    }

    delete it;
    return result;
}

template<class T>
T Sequence<T>::reduce(T (*func)(const T&, const T&), const T& init_value) const {
    T value = init_value;

    auto it = this->get_enumerator();
    while (it->has_more_elements())
        value = func(value, it->next());

    delete it;
    return value;
}

template<class T>
const T& Sequence<T>::operator[](int index) const {
    return this->get(index);
}

template<class T>
bool Sequence<T>::operator==(const Sequence<T> &other) const {
    if (this == &other)
        return true;

    if (this->get_length() != other.get_length())
        return false;

    auto it1 = this->get_enumerator();
    auto it2 = other.get_enumerator();

    bool equal = true;
    while (it1->has_more_elements() && it2->has_more_elements()) {
        if (!(it1->next() == it2->next())) {   // Для сравнения элементов типа T достаточно оператора ==.
            equal = false;
            break;
        }
    }

    delete it1;
    delete it2;
    return equal;
}

template<class T>
Sequence<T> *Sequence<T>::operator+(const Sequence<T> &other) const {
    return this->concat(other);
}

// Получение элементов с результатом типа Option
template<class T>
Option<T> Sequence<T>::try_get_first() const {
    if (this->get_length() == 0)
        return Option<T>();

    return Option<T>(this->get_first());
}

template<class T>
Option<T> Sequence<T>::try_get_last() const {
    if (this->get_length() == 0)
        return Option<T>();

    return Option<T>(this->get_last());
}

template<class T>
Option<T> Sequence<T>::try_get(int index) const {
    if (index < 0 || index >= this->get_length())   // Индекс, равный длине последовательности, лежит за её пределами.
        return Option<T>();

    return Option<T>(this->get(index));
}
