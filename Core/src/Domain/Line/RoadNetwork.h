#pragma once

#include "DataStructure/AdjacencyGraph.hpp"
#include "Domain/TransitTables.h"

#include <map>

namespace smarttransit {

// 物理道路图只关心车辆能开到哪里。站台临时维护不改变图上的边。
class RoadNetwork {
public:
    explicit RoadNetwork(const TransitTables& tables);
    RoadChoices choices(StationNodeId from, StationNodeId to, std::size_t limit = 8) const;

private:
    const TransitTables& tables_;
    AdjacencyGraph<StationNodeId, RoadSegmentId> graph_;
    std::map<StationNodeId, std::size_t> index_;

    bool reachable(std::size_t from, std::size_t to, std::vector<bool> visited) const;
    void search(std::size_t from, std::size_t to, std::size_t limit,
                std::vector<bool>& visited, RoadPath& path, RoadChoices& result) const;
};

} // namespace smarttransit
