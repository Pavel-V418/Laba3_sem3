// Реализация хеш-функций. Подключается в конце hash_functions.hpp.
// Хешеры для конкретных типов - полные специализации (не шаблоны), поэтому их функции помечены inline
// (файл подключается во многие единицы трансляции).

inline HashCode mix_hash(HashCode h) {
    h ^= h >> 16; // сдвиг на 16 бит + XOR
    h *= 0x85ebca6bu; // размазать биты (При умножении каждый бит влияет на все биты выше себя)
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h;
}

inline HashCode hash_combine(HashCode seed, HashCode value) {
    return seed ^ (mix_hash(value) + 0x9e3779b9u + (seed << 6) + (seed >> 2));
}

/*============ Целые числа ============*/

inline HashCode Hasher<int>::operator()(int key) const {
    return static_cast<HashCode>(key); // принимает int -> возвращает unsigned int
}

inline HashCode Hasher<unsigned int>::operator()(unsigned int key) const {
    return key;
}

inline HashCode Hasher<long long>::operator()(long long key) const {
    unsigned long long k = static_cast<unsigned long long>(key);
    return static_cast<HashCode>(k ^ (k >> 32)); //
}

inline HashCode Hasher<char>::operator()(char key) const {
    return static_cast<HashCode>(static_cast<unsigned char>(key)); //un char -> расширение до 32 бит
}

/*============ Вещественные числа ============*/

inline HashCode Hasher<double>::operator()(double key) const {
    if (key == 0.0)
        return 0; // 0.0 == -0.0, но биты у них разные - иначе нарушится обязательное условие

    unsigned long long bits;
    std::memcpy(&bits, &key, sizeof(bits));
    return static_cast<HashCode>(bits ^ (bits >> 32));
}

/*============ Строки ============*/

inline HashCode Hasher<std::string>::operator()(const std::string& key) const {
    HashCode h = 2166136261u;           // offset basis
    for (std::size_t i = 0; i < key.size(); i++) {
        h ^= static_cast<unsigned char>(key[i]);
        h *= 16777619u;                 // FNV prime
    }
    return h;
}

/*============ Кортежи ============*/

template<class A, class B>
HashCode Hasher<Pair<A, B>>::operator()(const Pair<A, B>& p) const {
    HashCode h = Hasher<A>()(p.key);
    h = hash_combine(h, Hasher<B>()(p.value));
    return h;
}

inline HashCode Hasher<CompositeKey<>>::operator()(const CompositeKey<>&) const {
    return 0;
}

template<class Head, class... Tail>
HashCode Hasher<CompositeKey<Head, Tail...>>::operator()(const CompositeKey<Head, Tail...>& key) const {
    HashCode h = Hasher<Head>()(key.head);
    return hash_combine(h, Hasher<CompositeKey<Tail...>>()(key.tail));
}
