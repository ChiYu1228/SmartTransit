#pragma once

#include <cstddef>
#include <list>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace smarttransit {

// 有向邻接表。顶点按下标访问，每个顶点只挂自己的出边链表。
template <typename Vertex, typename Edge>
class AdjacencyGraph {
public:
    using size_type = std::size_t;

    struct Arc {
        size_type id;  // 图内边编号，用来区分起点和终点都相同的边
        size_type to;  // 终点在顶点数组中的下标
        Edge data;     // 由调用方定义，例如区间距离、行驶时间
    };

    bool empty() const { return vertices_.empty(); }
    size_type vertexCount() const { return vertices_.size(); }

    size_type edgeCount() const
    {
        size_type count = 0;
        for (const auto& node : vertices_) {
            count += node.outgoing.size();
        }
        return count;
    }

    size_type addVertex(Vertex value)
    {
        vertices_.push_back({std::move(value), {}});
        return vertexCount() - 1;
    }

    const Vertex& vertex(size_type index) const
    {
        return vertices_.at(index).data;
    }

    // 按顶点数据查找第一个匹配项。遍历图时可以直接使用边的 to 下标。
    std::optional<size_type> findVertex(const Vertex& value) const
    {
        for (size_type i = 0; i < vertexCount(); ++i) {
            if (vertices_[i].data == value) {
                return i;
            }
        }
        return std::nullopt;
    }

    // 只增加 from 到 to 的边。反向通行时另加一条，两个方向可以有不同的数据。
    size_type addEdge(size_type from, size_type to, Edge data)
    {
        if (from >= vertexCount() || to >= vertexCount()) {
            throw std::out_of_range("Invalid edge endpoint");
        }
        vertices_[from].outgoing.push_back({nextEdgeId_, to, std::move(data)});
        return nextEdgeId_++;
    }

    // 返回只读链表，避免外部直接改动端点或插入非法下标。
    const std::list<Arc>& outgoing(size_type from) const
    {
        return vertices_.at(from).outgoing;
    }

    bool updateEdge(size_type from, size_type edgeId, Edge data)
    {
        for (auto& arc : vertices_.at(from).outgoing) {
            if (arc.id == edgeId) {
                arc.data = std::move(data);
                return true;
            }
        }
        return false;
    }

    bool removeEdge(size_type from, size_type edgeId)
    {
        auto& edges = vertices_.at(from).outgoing;
        for (auto it = edges.begin(); it != edges.end(); ++it) {
            if (it->id == edgeId) {
                edges.erase(it);
                return true;
            }
        }
        return false;
    }

    void removeVertex(size_type index)
    {
        if (index >= vertexCount()) {
            throw std::out_of_range("Invalid vertex index");
        }

        // 删除顶点时，它的所有出边和自环随链表一起释放。
        vertices_.erase(vertices_.begin() + static_cast<std::ptrdiff_t>(index));

        // 其余顶点中，指向被删顶点的边要移除；指向后续顶点的下标要减一。
        for (auto& node : vertices_) {
            auto& edges = node.outgoing;
            for (auto it = edges.begin(); it != edges.end(); ) {
                if (it->to == index) {
                    it = edges.erase(it);
                } else {
                    if (it->to > index) {
                        --it->to;
                    }
                    ++it;
                }
            }
        }
    }

    void clear() { vertices_.clear(); }

private:
    struct VertexNode {
        Vertex data;
        std::list<Arc> outgoing;
    };

    std::vector<VertexNode> vertices_;
    size_type nextEdgeId_ = 1;
};

} // namespace smarttransit
