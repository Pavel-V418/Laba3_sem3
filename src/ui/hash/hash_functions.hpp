#pragma once

#include <string>
#include <cstring>   // memcpy
#include "../common/pair.hpp"
#include "../common/composite_key.hpp"

// первый этап создания ключа
using HashCode = unsigned int;

// Финализатор MurmurHash3: "перемешивает" биты, чтобы близкие хеши (1, 2, 3...) попадали в далёкие друг от друга корзины
inline HashCode mix_hash(HashCode h);

// Комбинирование двух хешей
// нужна для составных ключей (хеш пары или кортежа)
inline HashCode hash_combine(HashCode seed, HashCode value);

// Объявление Общего шаблона; не определен специально: для неподдерживаемого типа будет ошибка компиляции,
// а не молча плохой хеш.
template<class T>
struct Hasher;

/*============ Целые числа ============*/

template<>
struct Hasher<int> {
    HashCode operator()(int key) const; // operator() - оператор «вызова». Он позволяет использовать объект как функцию
};

template<>
struct Hasher<unsigned int> {
    HashCode operator()(unsigned int key) const;
};

template<>
struct Hasher<long long> {
    HashCode operator()(long long key) const;
};

template<>
struct Hasher<char> {
    HashCode operator()(char key) const;
};

/*============ Вещественные числа ============*/

template<>
struct Hasher<double> {
    HashCode operator()(double key) const;
};

/*============ Строки ============*/

// FNV-1a: простой и хорошо распределяющий хеш для строк
template<>
struct Hasher<std::string> {
    HashCode operator()(const std::string& key) const;
};

/*============ Кортежи ============*/

// Пара (например, (фамилия, год рождения) или (i, j) у разреженной матрицы).
// Хешируем каждую компоненту своим хешером и комбинируем.
template<class A, class B>
struct Hasher<Pair<A, B>> {
    HashCode operator()(const Pair<A, B>& p) const;
};

// Составной ключ произвольной длины (common/composite_key.hpp).

// Рекурсия по той же схеме "голова + хвост":
//     hash(a, b, c) = combine(hash(a), combine(hash(b), combine(hash(c), 0)))
// hash_combine несимметричен, поэтому (1, 2) и (2, 1) получают разные хеши.
// Равные ключи (все компоненты ==) дают равные хеши - обязательное условие для таблицы.
template<>
struct Hasher<CompositeKey<>> {
    HashCode operator()(const CompositeKey<>&) const;
};

template<class Head, class... Tail>
struct Hasher<CompositeKey<Head, Tail...>> {
    HashCode operator()(const CompositeKey<Head, Tail...>& key) const;
};

#include "hash_functions.tpp"
