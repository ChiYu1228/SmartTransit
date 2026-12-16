#pragma once

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace smarttransit {

// front 指向队首，rear 是下一次尾插的位置。用 count 区分队空和队满。
template <typename T>
class ArrayDeque {
public:
    using size_type = std::size_t;

    explicit ArrayDeque(size_type capacity = 8) : data_(capacity == 0 ? 1 : capacity) {}

    size_type size() const { return count_; }
    size_type capacity() const { return data_.size(); }
    bool empty() const { return count_ == 0; }

    size_type frontIndex() const { return front_; }
    size_type rearIndex() const { return (front_ + count_) % capacity(); }

    void pushFront(T value)
    {
        ensureSpace();
        const size_type index = previous(front_);
        data_[index].emplace(std::move(value));
        front_ = index;
        ++count_;
    }

    void pushBack(T value)
    {
        ensureSpace();
        data_[rearIndex()].emplace(std::move(value));
        ++count_;
    }

    T popFront()
    {
        checkNotEmpty();
        T value = std::move(*data_[front_]);
        data_[front_].reset();
        front_ = (front_ + 1) % capacity();
        --count_;
        return value;
    }

    T popBack()
    {
        checkNotEmpty();
        // rear 指向尾插位置，退一格才是当前队尾。
        const size_type index = previous(rearIndex());
        T value = std::move(*data_[index]);
        data_[index].reset();
        --count_;
        return value;
    }

    const T& front() const
    {
        checkNotEmpty();
        return *data_[front_];
    }

    const T& back() const
    {
        checkNotEmpty();
        return *data_[previous(rearIndex())];
    }

    void clear()
    {
        for (size_type i = 0; i < count_; ++i) {
            data_[(front_ + i) % capacity()].reset();
        }
        front_ = 0;
        count_ = 0;
    }

    // 移动时把数组和下标一起交给新队列，原队列可继续使用。
    ArrayDeque(const ArrayDeque&) = default;
    ArrayDeque(ArrayDeque&& other) : ArrayDeque(1) { swap(other); }

    ArrayDeque& operator=(ArrayDeque other)
    {
        swap(other);
        return *this;
    }

    void swap(ArrayDeque& other)
    {
        data_.swap(other.data_);
        std::swap(front_, other.front_);
        std::swap(count_, other.count_);
    }

private:
    // 空槽不需要构造 T，出队时 reset() 立即释放该元素持有的资源。
    std::vector<std::optional<T>> data_;
    size_type front_ = 0;
    size_type count_ = 0;

    size_type previous(size_type index) const
    {
        return index == 0 ? capacity() - 1 : index - 1;
    }

    void checkNotEmpty() const
    {
        if (empty()) {
            throw std::out_of_range("ArrayDeque is empty");
        }
    }

    void ensureSpace()
    {
        if (count_ < capacity()) {
            return;
        }

        // 满队扩容：从队首开始按逻辑顺序搬运，跨过数组末尾后回到下标 0。
        std::vector<std::optional<T>> larger(capacity() * 2);
        for (size_type i = 0; i < count_; ++i) {
            const size_type index = (front_ + i) % capacity();
            larger[i].emplace(std::move(*data_[index]));
        }
        data_.swap(larger);
        front_ = 0;
    }
};

} // namespace smarttransit
