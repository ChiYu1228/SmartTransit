#pragma once

#include <utility>
#include <vector>

// 用下标从 0 开始的数组存完全二叉树，父结点不大于两个孩子。
template<class T>
class MinHeap {
private:
    std::vector<T> data;

public:
    bool empty() const { return data.empty(); }
    int size() const { return static_cast<int>(data.size()); }
    const T& top() const { return data[0]; }

    void push(const T& value) {
        data.push_back(value);
        int child = size() - 1;

        // 新元素放在末尾，反复和父结点比较，完成上浮。
        while (child > 0) {
            int parent = (child - 1) / 2;
            if (!(data[child] < data[parent])) break;
            std::swap(data[child], data[parent]);
            child = parent;
        }
    }

    void pop() {
        if (empty()) return;
        data[0] = data.back();
        data.pop_back();

        // 末尾元素补到堆顶，每次选较小的孩子交换，完成下沉。
        int parent = 0;
        while (2 * parent + 1 < size()) {
            int child = 2 * parent + 1;
            if (child + 1 < size() && data[child + 1] < data[child])
                ++child;
            if (!(data[child] < data[parent])) break;
            std::swap(data[parent], data[child]);
            parent = child;
        }
    }
};
