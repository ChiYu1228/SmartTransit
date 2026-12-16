#pragma once

#include <cstddef>
#include <functional>
#include <list>
#include <stdexcept>
#include <utility>
#include <vector>

namespace smarttransit {

// 拉链法：每个桶是一条链表，哈希值决定桶，键是否相等决定是哪条记录。
template <typename Key, typename Value>
class HashTable {
public:
    using size_type = std::size_t;
    using HashFunction = size_type (*)(const Key&);

    explicit HashTable(HashFunction hash = defaultHash) : buckets_(16), hash_(hash)
    {
        if (hash_ == nullptr) {
            throw std::invalid_argument("Hash function cannot be null");
        }
    }

    size_type size() const { return size_; }
    bool empty() const { return size_ == 0; }
    size_type bucketCount() const { return buckets_.size(); }
    double loadFactor() const { return static_cast<double>(size_) / bucketCount(); }

    // 不允许重复键。只有新增记录会触发扩容。
    bool insert(Key key, Value value)
    {
        const size_type code = hash_(key);
        for (const auto& entry : buckets_[code % bucketCount()]) {
            if (entry.key == key) {
                return false;
            }
        }

        // 再插入一条会使负载因子超过 1，此时先扩容再计算桶下标。
        if (size_ == bucketCount()) {
            rehash();
        }
        buckets_[code % bucketCount()].push_back({std::move(key), std::move(value), code});
        ++size_;
        return true;
    }

    // 查询只读。未命中时返回空指针，修改记录统一走 update。
    const Value* find(const Key& key) const
    {
        for (const auto& entry : buckets_[hash_(key) % bucketCount()]) {
            if (entry.key == key) {
                return &entry.value;
            }
        }
        return nullptr;
    }

    bool contains(const Key& key) const { return find(key) != nullptr; }

    bool update(const Key& key, Value value)
    {
        for (auto& entry : buckets_[hash_(key) % bucketCount()]) {
            if (entry.key == key) {
                entry.value = std::move(value);
                return true;
            }
        }
        return false;
    }

    bool erase(const Key& key)
    {
        auto& bucket = buckets_[hash_(key) % bucketCount()];
        for (auto it = bucket.begin(); it != bucket.end(); ++it) {
            if (it->key == key) {
                bucket.erase(it);
                --size_;
                return true;
            }
        }
        return false;
    }

    void clear()
    {
        for (auto& bucket : buckets_) {
            bucket.clear();
        }
        size_ = 0;
    }

    // 取出全部键供统计和关联检查使用。桶的遍历顺序不代表业务顺序。
    std::vector<Key> keys() const
    {
        std::vector<Key> result;
        result.reserve(size_);
        for (const auto& bucket : buckets_) {
            for (const auto& entry : bucket) {
                result.push_back(entry.key);
            }
        }
        return result;
    }

    // 桶数翻倍，按新桶数取余。splice 把链表节点直接接到新桶，记录本身无需复制。
    void rehash()
    {
        std::vector<std::list<Entry>> larger(bucketCount() * 2);
        for (auto& bucket : buckets_) {
            while (!bucket.empty()) {
                const size_type index = bucket.front().hashCode % larger.size();
                auto& target = larger[index];
                target.splice(target.end(), bucket, bucket.begin());
            }
        }
        buckets_.swap(larger);
    }

    // 桶、记录数和哈希函数要一起交换。移动后原表仍是一张可用的空表。
    HashTable(const HashTable&) = default;
    HashTable(HashTable&& other) : HashTable(other.hash_) { swap(other); }

    HashTable& operator=(HashTable other)
    {
        swap(other);
        return *this;
    }

    void swap(HashTable& other)
    {
        buckets_.swap(other.buckets_);
        std::swap(size_, other.size_);
        std::swap(hash_, other.hash_);
    }

private:
    struct Entry {
        Key key;
        Value value;
        size_type hashCode;  // 保存取余前的哈希值，扩容时可以直接复用。
    };

    std::vector<std::list<Entry>> buckets_;
    size_type size_ = 0;
    HashFunction hash_;

    static size_type defaultHash(const Key& key)
    {
        return std::hash<Key>{}(key);
    }
};

} // namespace smarttransit
