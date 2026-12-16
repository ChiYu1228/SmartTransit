#pragma once

#include <SmartTransit/DTO/Operation.h>
#include "DataStructure/HashTable.hpp"
#include "DataStructure/SeqList.hpp"

namespace smarttransit {

struct TransitTables;

// 一条运行路径上的物理点。停靠编号与道路点下标分开，快线可通过多个点而不停。
struct TimedPoint {
    RoutePoint point;
    std::size_t stopIndex = 0;
    std::size_t nextOpen = 0;  // 指向后面第一个可上下客的点，表长表示没有下一站
};

struct TripTimeline {
    SeqList<TimedPoint> points;
    TripPosition locate(const TripInfo& trip, std::int64_t now) const;
};

// 从已经校验过的表派生。一个方向的所有班次共享同一份累计时间和里程。
struct OperationIndex {
    HashTable<RoutePatternId, TripTimeline> timelines{hashId};
    HashTable<TripId, TripInfo> departures{hashId};

    void addPattern(const TransitTables& data, RoutePatternId id, const SeqList<LineStopId>& order);
    std::string addTrips(const TransitTables& data);
};

} // namespace smarttransit
