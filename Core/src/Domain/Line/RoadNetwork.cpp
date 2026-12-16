#include "RoadNetwork.h"

#include "DataStructure/ArrayDeque.hpp"

#include <algorithm>

namespace smarttransit {

RoadNetwork::RoadNetwork(const TransitTables& tables) : tables_(tables)
{
    for (auto id : tables.stationNodes.keys()) {
        index_[id] = graph_.addVertex(id);
    }
    auto roads = tables.roadSegments.keys();
    std::sort(roads.begin(), roads.end());
    for (auto id : roads) {
        const auto& road = *tables.roadSegments.find(id);
        graph_.addEdge(index_.at(road.from), index_.at(road.to), id);
    }
}

// 排除当前路径已经走过的顶点，用 BFS 跳过无法到达终点的分支。
bool RoadNetwork::reachable(std::size_t from, std::size_t to, std::vector<bool> visited) const
{
    ArrayDeque<std::size_t> queue;
    queue.pushBack(from);
    visited[from] = true;
    while (!queue.empty()) {
        auto u = queue.popFront();
        for (const auto& arc : graph_.outgoing(u)) {
            if (arc.to == to) return true;
            if (visited[arc.to]) continue;
            visited[arc.to] = true;
            queue.pushBack(arc.to);
        }
    }
    return false;
}

// DFS 保留走过的路段编号。即使端点相同，平行道路也是不同方案。
void RoadNetwork::search(std::size_t from, std::size_t to, std::size_t limit,
                         std::vector<bool>& visited, RoadPath& path, RoadChoices& result) const
{
    visited[from] = true;
    for (const auto& arc : graph_.outgoing(from)) {
        if (arc.to != to && visited[arc.to]) continue;
        path.push_back(arc.data);
        if (arc.to == to) {
            if (result.paths.size() == limit) result.more = true;
            else result.paths.push_back(tables_.describeRoads(path));
        } else if (reachable(arc.to, to, visited)) {
            search(arc.to, to, limit, visited, path, result);
        }
        path.pop_back();
        if (result.more) break;
    }
    visited[from] = false;
}

RoadChoices RoadNetwork::choices(StationNodeId from, StationNodeId to, std::size_t limit) const
{
    RoadChoices result;
    if (!index_.count(from) || !index_.count(to)) return result;
    std::vector<bool> visited(graph_.vertexCount(), false);
    RoadPath path;
    search(index_.at(from), index_.at(to), limit, visited, path, result);
    return result;
}

} // namespace smarttransit
