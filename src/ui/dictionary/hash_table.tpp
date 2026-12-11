// Реализация хеш-таблицы HashTable и её итератора. Подключается в конце hash_table.hpp.

template<class TKey, class TValue, class Hash>
HashTable<TKey, TValue, Hash>::HashTable(int initial_capacity, double p, double q, Hash hash)
    : buckets_(),
      count_(0),
      min_capacity_(initial_capacity),
      p_(p),
      q_(q),
      hash_(hash),
      seed_(INITIAL_SEED),
      seed_changed_since_resize_(false),
      rebuild_count_(0) {
    if (initial_capacity < 1)
        throw std::invalid_argument("HashTable: initial capacity must be positive");
    if (!(q > 1.0) || !(p >= q)) // условие p >=q > 1
        throw std::invalid_argument("HashTable: parameters must satisfy p >= q > 1");

    buckets_ = std::make_unique<Buckets>(initial_capacity);
}

template<class TKey, class TValue, class Hash>
HashTable<TKey, TValue, Hash>::HashTable(const HashTable& other)
    : buckets_(std::make_unique<Buckets>(*other.buckets_)),
      count_(other.count_),
      min_capacity_(other.min_capacity_),
      p_(other.p_),
      q_(other.q_),
      hash_(other.hash_),
      seed_(other.seed_),
      seed_changed_since_resize_(other.seed_changed_since_resize_),
      rebuild_count_(other.rebuild_count_) {}

template<class TKey, class TValue, class Hash>
HashTable<TKey, TValue, Hash>& HashTable<TKey, TValue, Hash>::operator=(const HashTable& other) {
    if (this != &other) {
        std::unique_ptr<Buckets> copy = std::make_unique<Buckets>(*other.buckets_);
        buckets_ = std::move(copy);   // старый массив удалит unique_ptr
        count_ = other.count_;
        min_capacity_ = other.min_capacity_;
        p_ = other.p_;
        q_ = other.q_;
        hash_ = other.hash_;
        seed_ = other.seed_;
        seed_changed_since_resize_ = other.seed_changed_since_resize_;
        rebuild_count_ = other.rebuild_count_;
    }
    return *this;
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::get_count() const {
    return count_;
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::get_capacity() const {
    return buckets_->get_size();
}

template<class TKey, class TValue, class Hash>
const TValue* HashTable<TKey, TValue, Hash>::find(const TKey& key) const {
    const Bucket& bucket = buckets_->get(index_for(key));
    int pos = position_in_bucket(bucket, key);
    if (pos < 0)
        return nullptr;
    return &bucket.get(pos).value;
}

template<class TKey, class TValue, class Hash>
TValue* HashTable<TKey, TValue, Hash>::find(const TKey& key) {
    const HashTable* self = this;
    return const_cast<TValue*>(self->find(key)); // сам объект не const => снимать const безопасно
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::add(const TKey& key, const TValue& value) {
    int index = index_for(key);
    Bucket& bucket = bucket_at(index);
    if (position_in_bucket(bucket, key) >= 0)
        throw DuplicateKeyException();

    bucket.append(Item(key, value));
    count_++;

    if (count_ >= get_capacity()) {  // n == c => расширяем в q раз
        resize(grown_capacity());
    } else if (bucket.get_length() > MAX_CHAIN_LENGTH && !seed_changed_since_resize_) {
        //  слишком длинная цепочка => перестраиваем хеш-функцию
        seed_ = next_seed(seed_);
        rehash(get_capacity());
        seed_changed_since_resize_ = true;
    }
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::remove(const TKey& key) {
    Bucket& bucket = bucket_at(index_for(key));
    int pos = position_in_bucket(bucket, key);
    if (pos < 0)
        throw KeyNotFoundException();

    // порядок внутри цепочки не важен: ставим последний элемент на место удаляемого - O(1)
    int last = bucket.get_length() - 1;
    if (pos != last)
        bucket.set(bucket.get(last), pos);
    bucket.remove_at(last);
    count_--;

    // n <= c / p -> сжимаем в q раз
    if (count_ * p_ <= get_capacity()) {
        int new_capacity = shrunk_capacity();
        if (new_capacity < get_capacity())
            resize(new_capacity);
    }
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::clear() {
    buckets_ = std::make_unique<Buckets>(min_capacity_);
    count_ = 0;
    seed_changed_since_resize_ = false;
}

template<class TKey, class TValue, class Hash>
typename HashTable<TKey, TValue, Hash>::IteratorPtr HashTable<TKey, TValue, Hash>::get_iterator() const {
    return std::make_unique<Iterator>(*buckets_);
}

/*============ Статистика ============*/

template<class TKey, class TValue, class Hash>
double HashTable<TKey, TValue, Hash>::get_p() const { return p_; }

template<class TKey, class TValue, class Hash>
double HashTable<TKey, TValue, Hash>::get_q() const { return q_; }

template<class TKey, class TValue, class Hash>
double HashTable<TKey, TValue, Hash>::get_load_factor() const {
    return static_cast<double>(count_) / get_capacity();
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::get_max_chain_length() const {
    int result = 0;
    for (int i = 0; i < buckets_->get_size(); i++)
        if (buckets_->get(i).get_length() > result)
            result = buckets_->get(i).get_length();
    return result;
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::get_rebuild_count() const {
    return rebuild_count_;
}

/*============ Хеш-функция: второй этап ============*/

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::index_for(const TKey& key) const {
    return index_for(key, get_capacity());
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::index_for(const  TKey& key, int capacity) const {
    HashCode h = mix_hash(hash_(key) ^ seed_); // unsigned int
    return static_cast<int>(h % static_cast<HashCode>(capacity)); // превращает большое число h в номер корзины
}

template<class TKey, class TValue, class Hash>
HashCode HashTable<TKey, TValue, Hash>::next_seed(HashCode seed) {
    return seed * 1664525u + 1013904223u; // линейный конгруэнтный генератор (LCG)
}

/*============ Вспомогательные функции для корзин ============*/

template<class TKey, class TValue, class Hash>
typename HashTable<TKey, TValue, Hash>::Bucket& HashTable<TKey, TValue, Hash>::bucket_at(int index) {
    return const_cast<Bucket&>(buckets_->get(index));
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::position_in_bucket(const Bucket& bucket, const TKey& key) {
    for (int i = 0; i < bucket.get_length(); i++)
        if (bucket.get(i).key == key)
            return i;
    return -1;
}

/*============ Перестройка ============*/

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::grown_capacity() const {
    int capacity = get_capacity();
    int result = static_cast<int>(capacity * q_);
    if (result <= capacity)   // при q, близком к 1, и малом c округление могло "съесть" рост
        result = capacity + 1;
    return result;
}

template<class TKey, class TValue, class Hash>
int HashTable<TKey, TValue, Hash>::shrunk_capacity() const {
    int result = static_cast<int>(get_capacity() / q_);
    if (result < min_capacity_)
        result = min_capacity_;
    return result;
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::resize(int new_capacity) {
    rehash(new_capacity);
    seed_changed_since_resize_ = false;
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::rehash(int new_capacity) {
    std::unique_ptr<Buckets> new_buckets = std::make_unique<Buckets>(new_capacity);

    for (int i = 0; i < buckets_->get_size(); i++) {
        const Bucket& old_bucket = buckets_->get(i);
        for (int j = 0; j < old_bucket.get_length(); j++) {
            const Item& item = old_bucket.get(j);
            int index = index_for(item.key, new_capacity);
            const_cast<Bucket&>(new_buckets->get(index)).append(item);
        }
    }

    buckets_ = std::move(new_buckets);
    rebuild_count_++;
}

/*============ Итератор ============*/

template<class TKey, class TValue, class Hash>
HashTable<TKey, TValue, Hash>::Iterator::Iterator(const Buckets& buckets)
    : buckets_(buckets), bucket_(0), position_(0) {
    skip_empty_buckets();
}

template<class TKey, class TValue, class Hash>
bool HashTable<TKey, TValue, Hash>::Iterator::has_next() const {
    return bucket_ < buckets_.get_size();
}

template<class TKey, class TValue, class Hash>
bool HashTable<TKey, TValue, Hash>::Iterator::next() {
    if (!has_next())
        return false;

    position_++;
    if (position_ >= buckets_.get(bucket_).get_length()) {
        bucket_++;
        position_ = 0;
        skip_empty_buckets();
    }
    return has_next();
}

template<class TKey, class TValue, class Hash>
const typename HashTable<TKey, TValue, Hash>::Item& HashTable<TKey, TValue, Hash>::Iterator::get_current_item() const {
    if (!has_next())
        throw IteratorOutOfRangeException();
    return buckets_.get(bucket_).get(position_);
}

template<class TKey, class TValue, class Hash>
void HashTable<TKey, TValue, Hash>::Iterator::skip_empty_buckets() {
    while (bucket_ < buckets_.get_size() && buckets_.get(bucket_).get_length() == 0)
        bucket_++;
}
