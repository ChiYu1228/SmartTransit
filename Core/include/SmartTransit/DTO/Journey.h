#pragma once

#include <SmartTransit/Types/Id.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace smarttransit {

enum class RoutePreference { Recommended, Fastest, FewerTransfers, LessWalking };

struct JourneyQuery {
    StationId from;
    StationId to;
    // 不填时按线路估算。填入 clock.now() 后，只乘坐实际排好且未取消的班次。
    std::optional<std::int64_t> departure = {};
    RoutePreference preference = RoutePreference::Recommended;
    // 不指定具体节点时，起终点可选本站任一开放站台。途中换站台必须走通道。
    StationNodeId fromNode = {};
    StationNodeId toNode = {};
};

struct JourneyPoint {
    StationId stationId;
    StationNodeId nodeId;
    LineStopId stopId;       // 步行时为 0
    std::string stationName;
    std::string nodeName;
    bool open;               // 维修时可随车通过，不能上下客
};

enum class LegKind { Ride, Walk };

// 一次连续乘车合并为一段，一条步行通道单列一段。
struct JourneyLeg {
    LegKind kind = LegKind::Ride;
    std::string name;         // 路号或通道名
    LineId lineId;
    RoutePatternId patternId;
    TripId tripId;            // 估算模式下为 0
    WalkingEdgeId walkId;
    std::int64_t waitSeconds = 0;   // 上车前等待
    std::int64_t durationSeconds = 0;  // 本段行驶或步行耗时，不含等待
    std::int64_t distanceMeters = 0;
    std::vector<JourneyPoint> points;   // 包含本段的起点和终点
};

struct Journey {
    std::int64_t totalSeconds = 0;
    std::int64_t rideSeconds = 0;
    std::int64_t waitSeconds = 0;
    std::int64_t walkSeconds = 0;
    std::int64_t walkMeters = 0;
    int transfers = 0;
    double cost = 0;  // 按偏好折算的分钟数，仅用于排序
    std::optional<std::int64_t> arrival;  // 有出发时刻时才有预计到达时刻
    std::vector<JourneyLeg> legs;
};

} // namespace smarttransit
