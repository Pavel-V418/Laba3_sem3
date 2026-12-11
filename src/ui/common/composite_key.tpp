// Реализация составного ключа CompositeKey и make_key. Подключается в конце composite_key.hpp.

/*============ Пустой ключ ============*/

// CompositeKey<> - полная специализация (не шаблон), поэтому функции помечены inline.
inline bool CompositeKey<>::operator<(const CompositeKey&) const { return false; }
inline bool CompositeKey<>::operator==(const CompositeKey&) const { return true; }

/*============ Непустой ключ ============*/

template<class Head, class... Tail>
CompositeKey<Head, Tail...>::CompositeKey()
    : head(), tail() {}

template<class Head, class... Tail>
CompositeKey<Head, Tail...>::CompositeKey(const Head& first, const Tail&... rest)
    : head(first), tail(rest...) {}

template<class Head, class... Tail>
template<int I>
const auto& CompositeKey<Head, Tail...>::get() const {
    static_assert(I >= 0 && I < SIZE, "CompositeKey::get: index out of range"); //проверка компилятора
    if constexpr (I == 0)
        return head;
    else
        return tail.template get<I - 1>();
}

template<class Head, class... Tail>
template<int I>
auto& CompositeKey<Head, Tail...>::get() {
    static_assert(I >= 0 && I < SIZE, "CompositeKey::get: index out of range");
    if constexpr (I == 0)
        return head;
    else
        return tail.template get<I - 1>();
}

template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator<(const CompositeKey& other) const {
    if (head < other.head)
        return true;
    if (other.head < head)
        return false;
    return tail < other.tail;   // головы равны -> сравниваем хвосты
}

template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator==(const CompositeKey& other) const {
    return head == other.head && tail == other.tail;
}

// Остальные сравнения выражаются через < и ==
template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator!=(const CompositeKey& other) const { return !(*this == other); }

template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator>(const CompositeKey& other) const { return other < *this; }

template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator<=(const CompositeKey& other) const { return !(other < *this); }

template<class Head, class... Tail>
bool CompositeKey<Head, Tail...>::operator>=(const CompositeKey& other) const { return !(*this < other); }

/*============ make_key ============*/

template<class... Ts>
CompositeKey<detail::KeyComponentT<Ts>...> make_key(const Ts&... values) {
    return CompositeKey<detail::KeyComponentT<Ts>...>(values...);
}
