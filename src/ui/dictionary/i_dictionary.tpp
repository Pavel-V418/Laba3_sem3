// Реализация общих методов IDictionary. Подключается в конце i_dictionary.hpp.

template<class TKey, class TValue>
bool IDictionary<TKey, TValue>::is_empty() const {
    return get_count() == 0;
}

template<class TKey, class TValue>
bool IDictionary<TKey, TValue>::contains_key(const TKey& key) const {
    return find(key) != nullptr;
}

template<class TKey, class TValue>
const TValue& IDictionary<TKey, TValue>::get(const TKey& key) const {
    const TValue* value = find(key);
    if (value == nullptr)
        throw KeyNotFoundException();
    return *value;
}

template<class TKey, class TValue>
TValue& IDictionary<TKey, TValue>::get(const TKey& key) {
    TValue* value = find(key);
    if (value == nullptr)
        throw KeyNotFoundException();
    return *value;
}

template<class TKey, class TValue>
Option<TValue> IDictionary<TKey, TValue>::try_get(const TKey& key) const {
    const TValue* value = find(key);
    if (value == nullptr)
        return Option<TValue>();
    return Option<TValue>(*value);
}

template<class TKey, class TValue>
void IDictionary<TKey, TValue>::set(const TKey& key, const TValue& value) {
    TValue *place = find(key);
    if (place != nullptr)
        *place = value;
    else
        add(key, value);
}

template<class TKey, class TValue>
TValue& IDictionary<TKey, TValue>::get_or_add(const TKey& key, const TValue& default_value) {
    TValue* place = find(key);
    if (place != nullptr)
        return *place;

    add(key, default_value);
    return *find(key);
}

template<class TKey, class TValue>
std::unique_ptr<MutableArraySequence<TKey>> IDictionary<TKey, TValue>::get_keys() const {
    auto keys = std::make_unique<MutableArraySequence<TKey>>();
    for (IteratorPtr it = get_iterator(); it->has_next(); it->next()) {
        keys->append(it->get_current_item().key);
    }
    return keys;
}

template<class TKey, class TValue>
std::unique_ptr<MutableArraySequence<TValue>> IDictionary<TKey, TValue>::get_values() const {
    auto values = std::make_unique<MutableArraySequence<TValue>>();
    for (IteratorPtr it = get_iterator(); it->has_next(); it->next()) {
        values->append(it->get_current_item().value);
    }
    return values;
}
