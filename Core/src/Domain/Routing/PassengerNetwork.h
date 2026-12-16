#pragma once

#include "DataStructure/AdjacencyGraph.hpp"
#include "DataStructure/HashTable.hpp"
#include "Domain/TransitTables.h"

#include <list>
#include <map>
#include <optional>
#include <vector>

namespace smarttransit {

// 乘车图的一条边是相邻两次计划停靠。平行边用路径和停靠编号区分。
struct TransitEdge {
    RoutePatternId patternId;
    LineStopId fromStop;
    LineStopId toStop;
    std::int64_t offsetSeconds;    // 从首站开到本边起点的累计时间
    std::int64_t travelSeconds;
    bool terminal;                 // 到达本趟终点，包括环线跑完一圈
};

struct Departure {
    TripId tripId;
    std::int64_t time;
};

// 查询时从已提交的表构建。车沿站点图开，人沿站内节点之间的有向通道走。
class PassengerNetwork {
public:
    using RideGraph = AdjacencyGraph<StationId, TransitEdge>;
    using WalkGraph = AdjacencyGraph<StationNodeId, WalkingEdgeId>;

    PassengerNetwork(const TransitTables& data, bool useTimetable);
    const std::list<RideGraph::Arc>& ridesFrom(StationId station) const;
    const std::list<WalkGraph::Arc>& walksFrom(StationNodeId node) const;

    // 返回赶得上的最早一班车及其在当前站台的发车时刻。
    std::optional<Departure> nextDeparture(const TransitEdge& edge, std::int64_t ready) const;

private:
    RideGraph rides_;
    WalkGraph walks_;
    HashTable<StationId, std::size_t> stations_{hashId};
    HashTable<StationNodeId, std::size_t> nodes_{hashId};
    std::map<RoutePatternId, std::vector<Departure>> timetable_;

    void buildRides(const TransitTables& data);
    void buildWalks(const TransitTables& data);
    void buildTimetable(const TransitTables& data);
};

} // namespace smarttransit
