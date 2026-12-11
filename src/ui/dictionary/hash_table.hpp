#pragma once

#include <memory>
#include <stdexcept>
#include <utility>   // std::move для unique_ptr
#include "i_dictionary.hpp"
#include "../hash/hash_functions.hpp"
#include "LR2/dynamicArray.hpp"
#include "LR2/mutableArraySequence.hpp"

template<class TKey, class TValue, class Hash = Hasher<TKey>>
class HashTable : public IDictionary<TKey, TValue> {

public:
    using Item = typename IDictionary<TKey, TValue>::Item;
    using IteratorPtr = typename IDictionary<TKey, TValue>::IteratorPtr;

    // константы
    static constexpr int DEFAULT_CAPACITY = 8; // начальное число корзин
    static constexpr double DEFAULT_P = 4.0; // порог сжатия
    static constexpr double DEFAULT_Q = 2.0; // во сколько раз изменяем размер хеш-таблицы
    static constexpr int MAX_CHAIN_LENGTH = 8; // цепочка длиннее считается "плохой коллизией"

    // static constexpr значит, что это константы класса, известные на этапе компиляции, общие для всех объектов.

    explicit HashTable(int initial_capacity = DEFAULT_CAPACITY, double p = DEFAULT_P, double q = DEFAULT_Q,Hash hash = Hash());

    // Глубокое копирование (у DynamicArray и ArraySequence оно уже реализовано)
    HashTable(const HashTable& other);

    HashTable& operator=(const HashTable& other);

    int get_count() const override;

    // Вместимость = число корзин: столько элементов помещается без перестройки (n < c)
    int get_capacity() const override;

    const TValue* find(const TKey& key) const override;

    TValue* find(const TKey& key) override;

    void add(const TKey& key, const TValue& value) override;

    void remove(const TKey& key) override;

    void clear() override;

    // итератор становится недействительным после add/remove/clear
    // (корзины могут переехать в новый массив при перестройке)
    IteratorPtr get_iterator() const override;

    // Статистика (для тестов и бенчмарков)

    double get_p() const;
    double get_q() const;

    // n/c коэффициент
    double get_load_factor() const;

    // самая длинная цепочка
    int get_max_chain_length() const;

    // Сколько раз таблица перекладывала все элементы (расширение, сжатие, смена seed)
    int get_rebuild_count() const;

private:
    using Bucket = MutableArraySequence<Item>; // корзина
    using Buckets = DynamicArray<Bucket>; // массив корзин (для адресации по индексу)

    static constexpr HashCode INITIAL_SEED = 0;

    std::unique_ptr<Buckets> buckets_; // указатель: при перестройке просто подменяем массив, без копирования
    int count_;
    int min_capacity_; // ниже этой вместимости не сжимаемся
    double p_; // порог сжатия
    double q_; // шаг изменения размера
    Hash hash_; // хешер
    HashCode seed_; // seed хеш-функции, меняется при перестройке из-за коллизий
    bool seed_changed_since_resize_; // предохранитель от O(n^2) перестроек (разрешает менять seed не более 1 раза м.у изменениями размера)
    int rebuild_count_; // статистика для тестов

    // Хеш-функция: второй этап
    // 1. Для текущего размера таблицы
    int index_for(const TKey& key) const;

    // возврат номера корзины
    // 2. Для произвольного размера таблицы (нужен для rehash)
    int index_for(const  TKey& key, int capacity) const;

    static HashCode next_seed(HashCode seed);

    /* Вспомогательные функции для корзин */

    // Возвращает корзину с номером index так, чтобы её можно было менять
    Bucket& bucket_at(int index);

    // линейный поиск ключа внутри корзины
    static int position_in_bucket(const Bucket& bucket, const TKey& key);

    /*============ Перестройка ============*/

    int grown_capacity() const;

    int shrunk_capacity() const;

    void resize(int new_capacity);

    // Перекладываем все элементы в новый массив корзин: O(n + c)
    void rehash(int new_capacity);

    /*============ Итератор (О-1.4) ============*/

    // Обходит корзины по порядку, пропуская пустые. Порядок элементов - произвольный.
    // Семантика как у SequenceDictionary::Iterator: has_next() == "есть текущий элемент".
    class Iterator : public IIterator<Item> {
    public:
        explicit Iterator(const Buckets& buckets);

        bool has_next() const override;

        bool next() override;

        const Item& get_current_item() const override;

    private:
        const Buckets& buckets_; // на какой массив смотрим
        int bucket_; // номер текущей корзины
        int position_; // номер элемента внутри корзины

        void skip_empty_buckets();
    };
};

#include "hash_table.tpp"
