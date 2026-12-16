#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace smarttransit {

// 用数组按层存储完全二叉树。compare(a, b) 为真时，a 的优先级高于 b。
template <typename T, typename Compare = std::less<T>>
class MinHeap {
public:
    using size_type = std::size_t;

    MinHeap() = default;
    explicit MinHeap(Compare compare) : compare_(std::move(compare)) {}

    // 批量建堆：从最后一个非叶节点开始，逐个向前调整到根节点。
    explicit MinHeap(std::vector<T> values, Compare compare = Compare{})
        : data_(std::move(values)), compare_(std::move(compare))
    {
        for (size_type i = size() / 2; i > 0; --i) {
            siftDown(i - 1);
        }
    }

    size_type size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }
    void clear() { data_.clear(); }

    const T& top() const
    {
        checkNotEmpty();
        return data_.front();
    }

    // 新元素放在数组末尾，再沿父节点方向上浮。
    void push(T value)
    {
        data_.push_back(std::move(value));
        siftUp(size() - 1);
    }

    // 交换堆顶和末尾，取出原堆顶，再让补到根上的元素下沉。
    T pop()
    {
        checkNotEmpty();
        if (size() > 1) {
            std::swap(data_.front(), data_.back());
        }
        T result = std::move(data_.back());
        data_.pop_back();
        siftDown(0);
        return result;
    }

private:
    std::vector<T> data_;
    Compare compare_{};

    void checkNotEmpty() const
    {
        if (empty()) {
            throw std::out_of_range("MinHeap is empty");
        }
    }

    void siftUp(size_type child)
    {
        while (child > 0) {
            const size_type parent = (child - 1) / 2;
            if (!compare_(data_[child], data_[parent])) {
                break;
            }
            std::swap(data_[child], data_[parent]);
            child = parent;
        }
    }

    void siftDown(size_type parent)
    {
        // 下标从 0 开始，只有下标小于 size() / 2 的节点才有孩子。
        while (parent < size() / 2) {
            const size_type left = parent * 2 + 1;
            const size_type right = left + 1;
            size_type smaller = left;

            // 先在左右孩子中选出较小者，右孩子可能不存在。
            if (right < size() && compare_(data_[right], data_[left])) {
                smaller = right;
            }
            if (!compare_(data_[smaller], data_[parent])) {
                break;
            }
            std::swap(data_[parent], data_[smaller]);
            parent = smaller;
        }
    }
};

} // namespace smarttransit
