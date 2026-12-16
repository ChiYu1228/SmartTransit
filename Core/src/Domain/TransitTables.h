#pragma once

#include "DataStructure/HashTable.hpp"
#include "Domain/Line/BusLine.h"
#include "Domain/Operation/Operations.h"
#include "Domain/Operation/OperationIndex.h"
#include "Domain/Station/Station.h"

#include <cstdint>
#include <optional>
#include <string>

namespace smarttransit {

class TransitStore;

// 一份公交数据。哈希表的键就是主键，行内只保存其余字段及外键。
struct TransitTables {
    TransitStore* store = nullptr;  // 由应用对象持有，离线内存示例不挂载存储
    std::optional<std::int64_t> simulationTime;
    std::uint64_t version = 0;  // 业务修改提交后递增，用于识别过期的预览

    std::uint64_t nextId = 1;  // 从 1 开始，编号只在草稿里分配，取消不会消耗编号
    std::uint32_t allocateId();

    HashTable<StationId, Station> stations{hashId};
    HashTable<StationNodeId, StationNode> stationNodes{hashId};
    HashTable<WalkingEdgeId, WalkingEdge> walkingEdges{hashId};

    HashTable<RoadSegmentId, RoadSegment> roadSegments{hashId};
    HashTable<LineId, BusLine> lines{hashId};
    HashTable<RoutePatternId, RoutePattern> patterns{hashId};
    HashTable<LineStopId, LineStop> lineStops{hashId};
    HashTable<LineStopId, RouteEdge> routeEdges{hashId};  // 键为出发停靠编号

    HashTable<ServicePlanId, ServicePlan> servicePlans{hashId};
    HashTable<ServicePeriodId, ServicePeriod> servicePeriods{hashId};
    HashTable<VehicleId, Vehicle> vehicles{hashId};
    HashTable<TripId, Trip> trips{hashId};
    HashTable<RunRecordId, RunRecord> runRecords{hashId};

    OperationIndex operations;  // 提交时重建的查询索引，不是独立的业务表

    // 整批数据装入或修改完再校验。空字符串表示通过，否则返回首个问题。
    std::string validate() const;
    std::string commit(TransitTables& draft);
    RoadChoice describeRoads(const RoadPath& roads) const;
    bool isNodeOpen(StationNodeId id) const;
    bool touchesRoad(StationNodeId id) const;
};

} // namespace smarttransit
