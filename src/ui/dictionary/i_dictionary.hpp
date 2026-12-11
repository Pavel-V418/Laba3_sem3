#pragma once

#include <memory>
#include "../common/pair.hpp"
#include "../common/exception.hpp"
#include "i_iterator.hpp"
#include "LR2/option.hpp"
#include "LR2/mutableArraySequence.hpp"

template<class TKey, class TValue>
class IDictionary {

public:
    using Item = Pair<TKey, TValue>;
    using IteratorPtr = std::unique_ptr<IIterator<Item>>;

    virtual ~IDictionary() = default;

    virtual int get_count() const = 0;
    virtual int get_capacity() const = 0;
    bool is_empty() const;

    virtual const TValue* find(const TKey& key) const = 0; // читать
    virtual TValue* find(const TKey& key) = 0; // менять

    virtual void add(const TKey& key, const TValue& value) = 0;
    virtual void remove(const TKey& key) = 0;

    virtual void clear() = 0;
    virtual IteratorPtr get_iterator() const = 0;

    // работают одинаково в любой структуре

    // есть ли ключ
    bool contains_key(const TKey& key) const;

    const TValue& get(const TKey& key) const; // полученное значение можно только читать

    TValue& get(const TKey& key); // полученное значение можно менять прямо внутри словаря

    Option<TValue> try_get(const TKey& key) const;

    void set(const TKey& key, const TValue& value);

    TValue& get_or_add(const TKey& key, const TValue& default_value = TValue());

    std::unique_ptr<MutableArraySequence<TKey>> get_keys() const;

    std::unique_ptr<MutableArraySequence<TValue>> get_values() const;
};

#include "i_dictionary.tpp"
