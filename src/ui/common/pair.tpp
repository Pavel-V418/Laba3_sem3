// Реализация шаблона Pair. Подключается в конце pair.hpp.

template<class TKey, class TValue>
Pair<TKey, TValue>::Pair()
    :key(), value() {}

template<class TKey, class TValue>
Pair<TKey, TValue>::Pair(const TKey& key, const TValue& value)
    : key(key), value(value) {}

template<class TKey, class TValue>
bool Pair<TKey, TValue>::operator==(const Pair& other) const {
    return key == other.key && value == other.value;
}

template<class TKey, class TValue>
bool Pair<TKey, TValue>::operator!=(const Pair& other) const {
    return !(*this == other);
}
