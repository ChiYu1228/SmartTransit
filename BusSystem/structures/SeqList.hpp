#pragma once

#include <vector>

// 顺序表下标从 0 开始。vector 负责分配和扩容，插入与删除时自己移动元素。
template<class T>
class SeqList {
private:
    std::vector<T> data;

public:
    int size() const { return static_cast<int>(data.size()); }
    bool empty() const { return data.empty(); }

    T& operator[](int index) { return data[index]; }
    const T& operator[](int index) const { return data[index]; }

    void pushBack(const T& value) {
        data.push_back(value);
    }

    bool insert(int index, T value) {
        if (index < 0 || index > size()) return false;

        // 先在表尾增加一个位置，再从后向前移动，避免覆盖原数据。
        data.push_back(value);
        for (int i = size() - 1; i > index; --i)
            data[i] = data[i - 1];
        data[index] = value;
        return true;
    }

    bool erase(int index) {
        if (index < 0 || index >= size()) return false;

        for (int i = index; i + 1 < size(); ++i)
            data[i] = data[i + 1];
        data.pop_back();
        return true;
    }
};
