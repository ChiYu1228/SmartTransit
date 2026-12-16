#pragma once

#include <SmartTransit/Types/Id.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace smarttransit {

struct VehicleInfo {
    VehicleId id;
    std::string fleetNumber;
    int capacity;
};

// 时间从运营日零点计算，次日凌晨 1 点写成 25 * 3600。
struct PeriodDraft {
    int startSeconds = 0;
    int endSeconds = 0;
    int headwaySeconds = 0;
    ServicePeriodId id = {};
};

struct ServicePlanDraft {
    std::uint64_t version = 0;
    ServicePlanId id;
    RoutePatternId patternId;
    int weekday = 0;  // 周一为 1
    std::vector<PeriodDraft> periods;
};

struct Trip {
    ServicePeriodId periodId;
    VehicleId vehicleId;
    int serviceDay = 0;
    int departureSeconds = 0;
};

struct TripBatch {
    std::uint64_t version = 0;
    ServicePlanId planId;
    int serviceDay = 0;
    std::vector<Trip> trips;
    bool more = false;
};

struct RunRecord {
    TripId tripId;
    int delaySeconds = 0;  // 发车相对计划的偏移，可以早发
    int boardings = 0;     // 全程累计上车人次
    bool cancelled = false;
};

struct RunRecordInfo {
    RunRecordId id;
    RunRecord record;
};

struct TripInfo {
    TripId id;
    Trip trip;
    RoutePatternId patternId;
    LineId lineId;
    std::optional<RunRecordInfo> record;
    // 统一时间轴，从模拟第 1 天零点开始算。已取消的班次没有出发和到达时刻。
    std::optional<std::int64_t> departure;
    std::optional<std::int64_t> arrival;
};

enum class RecordOrder { Departure, Delay, Boardings };

struct OperationStats {
    std::size_t trips = 0;
    std::size_t recorded = 0;
    std::size_t cancelled = 0;
    std::size_t delayed = 0;
    std::int64_t boardings = 0;
};

// 全线图按经过顺序排列，包含快线通过但不停靠的道路连接点。
// 末点没有出发道路。环线完成一圈后再次列出首站。
struct RoutePoint {
    StationNodeId nodeId;
    LineStopId stopId;       // 仅经过时为 0
    RoadSegmentId roadId;    // 从这个点出发的道路
    std::string name;
    bool open = false;       // 该班次能否在此上下客
    std::int64_t offsetSeconds = 0;
    std::int64_t distanceMeters = 0;
};

struct RouteProfile {
    RoutePatternId patternId;
    std::vector<RoutePoint> points;
};

enum class TripState { Waiting, AtStop, InTransit, Passing, Finished, Cancelled };

struct Arrival {
    LineStopId stopId;
    StationNodeId nodeId;
    std::string stationName;
    std::int64_t time;  // 统一时间轴上的预计到达时刻
};

struct TripPosition {
    TripId tripId;
    RoutePatternId patternId;
    TripState state = TripState::Waiting;
    // 两个下标都从 0 开始。pointIndex 对应全线图，stopIndex 对应最近经过的计划停靠。
    std::optional<std::size_t> pointIndex;
    std::optional<std::size_t> stopIndex;
    RoadSegmentId roadId;
    double progress = 0;         // 当前物理路段内的比例
    double distanceMeters = 0;   // 从首站开始的累计行驶距离
    std::optional<Arrival> nextStop;  // 下一个开放停靠点
};

} // namespace smarttransit
