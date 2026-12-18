#pragma once

#include <cstddef>
#include <list>
#include <vector>

// 拉链法处理冲突。哈希函数由建表时传入，同一桶内仍要逐个比较主键。
template<class Key, class Value>
class HashTable {
private:
    struct Entry {
        Key key;
        Value value;
    };

    static const int bucketCount = 101;
    std::list<Entry> buckets[bucketCount];
    int count = 0;

    using HashFunc = std::size_t (*)(const Key&);
    HashFunc hash;

public:
    explicit HashTable(HashFunc func) : hash(func) {}

    int size() const { return count; }

    const Value* find(const Key& key) const {
        const auto& bucket = buckets[hash(key) % bucketCount];
        for (const Entry& entry : bucket) {
            if (entry.key == key) return &entry.value;
        }
        return nullptr;
    }

    bool insert(const Key& key, const Value& value) {
        if (find(key)) return false;
        buckets[hash(key) % bucketCount].push_back({key, value});
        ++count;
        return true;
    }

    bool update(const Key& key, const Value& value) {
        auto& bucket = buckets[hash(key) % bucketCount];
        for (Entry& entry : bucket) {
            if (entry.key == key) {
                entry.value = value;
                return true;
            }
        }
        return false;
    }

    bool erase(const Key& key) {
        auto& bucket = buckets[hash(key) % bucketCount];
        for (auto it = bucket.begin(); it != bucket.end(); ++it) {
            if (it->key == key) {
                bucket.erase(it);
                --count;
                return true;
            }
        }
        return false;
    }

    // 站名检索、统计和文件保存需要遍历全表，这里只复制主键。
    std::vector<Key> keys() const {
        std::vector<Key> result;
        for (const auto& bucket : buckets) {
            for (const Entry& entry : bucket)
                result.push_back(entry.key);
        }
        return result;
    }
};
