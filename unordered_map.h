#pragma once
#include <iostream>
#include <cstddef>
#include "pair.h"
#include <string>
#include <bsoncxx/oid.hpp>
// ============== Собственные функции сравнения и хеширования ==============

// Сравнение по умолчанию — через оператор ==
template<typename T>
struct DefaultEqual {
    bool operator()(const T& a, const T& b) const {
        return a == b;
    }
};

// Хеширование по умолчанию — перегрузки через шаблонную специализацию
template<typename T>
struct DefaultHash;

// Для целых типов
template<>
struct DefaultHash<int> {
    std::size_t operator()(int val) const {
        val ^= val >> 16;
        val *= 0x85ebca6b;
        val ^= val >> 13;
        val *= 0xc2b2ae35;
        val ^= val >> 16;
        return static_cast<std::size_t>(val);
    }
};

template<>
struct DefaultHash<long> {
    std::size_t operator()(long val) const {
        return DefaultHash<int>{}(static_cast<int>(val ^ (val >> 32)));
    }
};

template<>
struct DefaultHash<std::size_t> {
    std::size_t operator()(std::size_t val) const {
        val ^= val >> 33;
        val *= 0xff51afd7ed558ccdULL;
        val ^= val >> 33;
        val *= 0xc4ceb9fe1a85ec53ULL;
        val ^= val >> 33;
        return val;
    }
};

template<>
struct DefaultHash<char> {
    std::size_t operator()(char c) const {
        return static_cast<std::size_t>(static_cast<unsigned char>(c));
    }
};

template<>
struct DefaultHash<bool> {
    std::size_t operator()(bool b) const {
        return b ? 123456789ULL : 987654321ULL;
    }
};

template<>
struct DefaultHash<bsoncxx::oid> {
    std::size_t operator()(const bsoncxx::oid& id) const {
        // FNV-1a по 12 байтам
        const std::size_t FNV_offset_basis = 14695981039346656037ULL;
        const std::size_t FNV_prime = 1099511628211ULL;

        std::size_t hash = FNV_offset_basis;
        const unsigned char* data = reinterpret_cast<const unsigned char*>(id.bytes());

        for (int i = 0; i < 12; ++i) {
            hash ^= static_cast<std::size_t>(data[i]);
            hash *= FNV_prime;
        }
        return hash;
    }
};

// Для строк — FNV-1a (быстро, просто, хорошо для учебных целей)
template<>
struct DefaultHash<std::string> {
    std::size_t operator()(const std::string& s) const {
        const std::size_t FNV_offset_basis = 14695981039346656037ULL;
        const std::size_t FNV_prime = 1099511628211ULL;

        std::size_t hash = FNV_offset_basis;
        for (char c : s) {
            hash ^= static_cast<unsigned char>(c);
            hash *= FNV_prime;
        }
        return hash;
    }
};

// Для всех остальных типов — fallback через reinterpret_cast (опасно, но для учебных целей допустимо)
// В реальности можно требовать явную специализацию, но пока оставим как запасной вариант
template<typename T>
struct DefaultHash {
    std::size_t operator()(const T& val) const {
        // Простой fallback: XOR первых sizeof(size_t) байт
        std::size_t h = 0;
        const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&val);
        for (size_t i = 0; i < sizeof(T) && i < sizeof(std::size_t); ++i) {
            h = (h << 8) | bytes[i];
        }
        return h;
    }
};

// ===========================================================================

// Таблица простых чисел для рехеширования
namespace detail {
    constexpr std::size_t primes[] = {
        53u, 97u, 193u, 389u, 769u, 1543u, 3079u, 6151u, 12289u, 24593u,
        49157u, 98317u, 196613u, 393241u, 786433u, 1572869u, 3145739u,
        6291469u, 12582917u, 25165843u, 50331653u, 100663319u, 201326611u,
        402653189u, 805306457u, 1610612741u, 3221225473u, 4294967291u
    };
    constexpr std::size_t num_primes = sizeof(primes) / sizeof(primes[0]);

    constexpr std::size_t next_prime(std::size_t n) {
        for (std::size_t i = 0; i < num_primes; ++i)
            if (primes[i] > n) return primes[i];
        return n * 2 + 1;
    }
}

template<typename Key, typename Value, typename Hash = DefaultHash<Key>, typename KeyEqual = DefaultEqual<Key>>
class MyUnorderedMap {
    private:
        // определяем корзину
        struct Bucket {
            Pair<const Key, Value> data;
            Bucket *next;
            Bucket(const Key& k, const Value& val) : data(k, val), next(nullptr) {}
            Bucket(Key&& k, Value&& val) : data(std::move(k), std::move(val)), next(nullptr) {}
        };

        Bucket** buckets; // набор корзин
        size_t count_elems = 0; // количетство элементов в хеш-таблице
        size_t bucket_count = 0; // количество корзин
        Hash hasher; // функция хеширования 
        KeyEqual equal; // функция для сравнения
        static const size_t INITIAL_BUCKETS = 17; // количетсво корзин при инициализации
        const double MAX_LOAD_FACTOR = 1.0; // коэффициент загрузки

        // метод вычисления индекса корзины
        size_t bucketIndex(const Key& key) const {
            return hasher(key) % bucket_count;
        }

        // метод увеличения списка корзин
        void rehash() {
            Bucket **old_buckets = buckets;
            size_t old_count = bucket_count;

            initBuckets(old_count * 2 + 1); // выделяем новую память под новый размер

            // переносим старые элементы
            for (size_t i = 0; i < old_count; i++) {
                Bucket *bucket = old_buckets[i];
                while (bucket != nullptr) {
                    Bucket *next = bucket->next;

                    size_t idx = bucketIndex(bucket->data.first);
                    bucket->next = buckets[idx];
                    buckets[idx] = bucket;
                    bucket = next;
                }
            }
            delete[] old_buckets; // освобождаем память от старых элементов
        }

        // метод создания нового списка корзин
        void initBuckets(size_t size) {
            bucket_count = size;
            buckets = new Bucket*[bucket_count]();
            // count_elems = 0;
        }

        // метод для освобождения памяти от списка корзин
        void clearBuckets() {
            if (buckets == nullptr) return;

            for (size_t i = 0; i < bucket_count; i++) {
                Bucket *bucket = buckets[i];
                while (bucket !=  nullptr) {
                    Bucket *next = bucket->next;
                    delete bucket;
                    bucket = next;
                }
            }
            delete[] buckets;
        }

    public:
        class iterator {
            const MyUnorderedMap *owner;
            size_t bucket_idx;
            Bucket *current;
            

            void go_next() {
                if (!owner) return;
                if (current && current->next) {
                    current = current->next;
                    return;
                }

                bucket_idx++;
                while (bucket_idx < owner->bucket_count) {
                    if (owner->buckets[bucket_idx] != nullptr) {
                        current = owner->buckets[bucket_idx];
                        return;
                    }
                    bucket_idx++;
                }
                current = nullptr;
                bucket_idx = owner->bucket_count;
            }

            public:
                // типы итератора
                using value_type = Pair<const Key, Value>;
                using reference = value_type&;
                using pointer = value_type*;
                using difference_type = std::ptrdiff_t;
                using iterator_category = std::forward_iterator_tag;

                // итератор
                iterator(const MyUnorderedMap *m, size_t idx, Bucket *p) : owner(m), bucket_idx(idx), current(p) {
                    if (owner && !current) {
                        while (bucket_idx < owner->bucket_count && owner->buckets[bucket_idx] == nullptr) {
                            bucket_idx++;
                        }
                        if (bucket_idx < owner->bucket_count) {
                            current = owner->buckets[bucket_idx];
                        } else {
                            current = nullptr;
                            bucket_idx = owner->bucket_count;
                        }
                    }
                }

                // опертор для разыменования
                reference operator*() const {
                    return const_cast<reference>(current->data);
                }

                // оператор для доступа к членам
                pointer operator->() const {
                    return const_cast<pointer>(&current->data);
                }

                // операторы инкремента
                iterator& operator++() {
                    go_next();
                    return *this;
                }

                // постфиксный инкремент
                iterator operator++(int) {
                    iterator tmp = *this;
                    go_next();
                    return tmp;
                }

                // операторы для сравнения
                bool operator==(const iterator& other) const {
                    if (!owner && !other.owner) return true;
                    if (!owner || !other.owner) return false;
                    return (owner == other.owner) && (bucket_idx == other.bucket_idx) && (current == other.current);
                }

                bool operator!=(const iterator& other) const {
                    return !(*this == other);
                }
        };

        // конструкторы
        MyUnorderedMap() {
            count_elems = 0;
            initBuckets(INITIAL_BUCKETS);
        }

        // конструктор перемещения
        MyUnorderedMap(MyUnorderedMap&& other) noexcept :
            buckets(other.buckets),
            count_elems(other.count_elems),
            bucket_count(other.bucket_count),
            hasher(std::move(other.hasher)),
            equal(std::move(other.equal))
        {
            other.buckets = nullptr;
            other.count_elems = 0;
            other.bucket_count = 0;
        }

        // конструктор копирования
        MyUnorderedMap(const MyUnorderedMap& other) :
            bucket_count(other.bucket_count),
            count_elems(other.count_elems),
            hasher(other.hasher),
            equal(other.equal)
        {
            buckets = new Bucket*[bucket_count]();
            try {
                for (size_t i = 0; i < other.bucket_count; i++) {
                    Bucket* src_node = other.buckets[i];
                    while (src_node != nullptr) {
                        Bucket* new_node = new Bucket(
                            src_node->data.first,
                            src_node->data.second
                        );

                        new_node->next = buckets[i];
                        buckets[i] = new_node;

                        src_node = src_node->next;
                    }
                }
            } catch (...) {
                clearBuckets();
                throw;
            }
        }

        // деструктор
        ~MyUnorderedMap() {
            clearBuckets();
        }

        // операторы
        Value& operator[](const Key& key) {
            size_t idx = bucketIndex(key);
            Bucket *current = buckets[idx];

            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return current->data.second;
                }
                current = current->next;
            }

            if (static_cast<double>(count_elems + 1) / bucket_count >= MAX_LOAD_FACTOR) {
                rehash();
                idx = bucketIndex(key);
            }

            Bucket *new_bucket = new Bucket(key, Value{});
            new_bucket->next = buckets[idx];
            buckets[idx] = new_bucket;
            count_elems++;
            return new_bucket->data.second;
        }


        Value& operator[](Key&& key) {
            size_t idx = bucketIndex(key);
            
            Bucket *current = buckets[idx];
            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return current->data.second;
                }
                current = current->next;
            }

            if (static_cast<double>(count_elems + 1) / bucket_count >= MAX_LOAD_FACTOR) {
                rehash();
                idx = bucketIndex(key);
            }

            Bucket *new_bucket = new Bucket(std::move(key), Value{});
            new_bucket->next = buckets[idx];
            buckets[idx] = new_bucket;
            count_elems++;

            return new_bucket->data.second;
        }


        MyUnorderedMap& operator=(MyUnorderedMap&& other) noexcept {
            if (this != &other) {
                clearBuckets();

                buckets = other.buckets;
                count_elems = other.count_elems;
                bucket_count = other.bucket_count;
                hasher = std::move(other.hasher);
                equal = std::move(other.equal);

                other.buckets = nullptr;
                other.count_elems = 0;
                other.bucket_count = 0;
            }

            return *this;
        }

        MyUnorderedMap& operator=(const MyUnorderedMap& other) {
            if (this != &other) {
                MyUnorderedMap tmp(other); // копирование
                swap(*this, tmp); 
            }
            return *this;
        }

        // методы
        size_t count(const Key& key) const {
            size_t idx = bucketIndex(key);
            Bucket *current = buckets[idx];
            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return 1;
                }
                current = current->next;
            }
            return 0;
        }

        size_t size() const {
            return count_elems;
        }

        bool empty() const {
            return count_elems == 0;
        }

        iterator find(const Key& key) {
            size_t idx = bucketIndex(key);
            Bucket *current = buckets[idx];
            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return iterator(this, idx, current);
                }
                current = current->next;
            }
            return end();
        }

        iterator end() {
            return iterator(this, bucket_count, nullptr);
        }

        iterator begin() {
            if (count_elems == 0) return end();

            size_t idx = 0;
            while (idx < bucket_count && buckets[idx] == nullptr) {
                idx++;
            }

            if (idx < bucket_count) {
                return iterator(this, idx, buckets[idx]);
            }
            return end();
        }

        Value& at(const Key& key) {
            size_t idx = bucketIndex(key);
            Bucket* current = buckets[idx];
            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return current->data.second;
                }
                current = current->next;
            }
            throw std::out_of_range("MyUnorderedMap::at: key not found");
        }


        const Value& at(const Key& key) const {
            size_t idx = bucketIndex(key);
            Bucket* current = buckets[idx];
            while (current != nullptr) {
                if (equal(current->data.first, key)) {
                    return current->data.second;
                }
                current = current->next;
            }
            throw std::out_of_range("MyUnorderedMap::at: key not found");
        }

        void clear() {
            for (size_t i = 0; i < bucket_count; i++) {
                Bucket* current = buckets[i];
                while (current != nullptr) {
                    Bucket* next = current->next;
                    delete current;
                    current = next;
                }
                buckets[i] = nullptr;
            }
            count_elems = 0;
        }
};