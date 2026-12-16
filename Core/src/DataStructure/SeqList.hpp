#pragma once

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace smarttransit {

// vector 负责连续存储、扩容、复制和移动。顺序表负责插入、删除和查找算法。
template <typename T>
class SeqList {
public:
    using size_type = std::size_t;

    SeqList() = default;
    explicit SeqList(size_type capacity) { data_.reserve(capacity); }
    SeqList(std::initializer_list<T> values) : data_(values) {}

    size_type size() const { return data_.size(); }
    size_type capacity() const { return data_.capacity(); }
    bool empty() const { return data_.empty(); }
    void reserve(size_type capacity) { data_.reserve(capacity); }
    void clear() { data_.clear(); }
    void swap(SeqList& other) { data_.swap(other.data_); }

    void pushBack(T value)
    {
        data_.push_back(std::move(value));
    }

    // 插入位置允许等于表长，此时直接追加到表尾。
    void insert(size_type index, T value)
    {
        if (index > size()) {
            throw std::out_of_range("SeqList insert index out of range");
        }

        // 新元素先放在表尾，再逐个向前交换，原有元素依次右移一位。
        data_.push_back(std::move(value));
        for (size_type i = size() - 1; i > index; --i) {
            std::swap(data_[i], data_[i - 1]);
        }
    }

    void erase(size_type index)
    {
        if (index >= size()) {
            throw std::out_of_range("SeqList erase index out of range");
        }

        // 后面的元素依次左移，最后去掉多余的尾元素。
        for (size_type i = index; i + 1 < size(); ++i) {
            data_[i] = std::move(data_[i + 1]);
        }
        data_.pop_back();
    }

    // 从 start 开始查找，传入上一次命中的下标 + 1 可继续查找重复元素。
    std::optional<size_type> find(const T& value, size_type start = 0) const
    {
        for (size_type i = start; i < size(); ++i) {
            if (data_[i] == value) {
                return i;
            }
        }
        return std::nullopt;
    }

    T& at(size_type index) { return data_.at(index); }
    const T& at(size_type index) const { return data_.at(index); }
    T& operator[](size_type index) { return at(index); }
    const T& operator[](size_type index) const { return at(index); }

    auto begin() { return data_.begin(); }
    auto end() { return data_.end(); }
    auto begin() const { return data_.begin(); }
    auto end() const { return data_.end(); }

private:
    std::vector<T> data_;
};

} // namespace smarttransit
