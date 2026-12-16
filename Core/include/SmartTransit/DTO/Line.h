#pragma once

#include <SmartTransit/DTO/Network.h>

namespace smarttransit {

enum class RouteDirection { Outbound, Inbound, Loop, InnerLoop, OuterLoop };

// 一个停靠记录和它到下一站的行驶路线。roads 为空时由系统匹配。
// 新停靠和新方向的 id 保持为 0，编辑已有记录时保留原 id。
struct StopDraft {
    StationNodeId nodeId;
    RoadPath roads = {};
    LineStopId id = {};
};

struct PatternDraft {
    RouteDirection direction = RouteDirection::Outbound;
    std::vector<StopDraft> stops = {};
    RoutePatternId id = {};
};

struct LineDraft {
    std::uint64_t version = 0;
    LineId id;
    std::string number;
    int fareCents = 0;
    std::vector<PatternDraft> patterns;
};

struct LineSummary {
    LineId id;
    std::string number;
    int fareCents;
};

struct StopInfo {
    LineStopId id;
    StationId stationId;
    StationNodeId nodeId;
    std::string stationName;
    std::string platformName;
    bool open;
    RoadChoice outgoing;  // 普通线路的末站没有出发区间
};

struct PatternInfo {
    RoutePatternId id;
    RouteDirection direction;
    std::vector<StopInfo> stops;
    std::int64_t distanceMeters = 0;
    std::int64_t baseTravelSeconds = 0;
};

struct LineInfo {
    LineSummary line;
    std::vector<PatternInfo> patterns;
};

} // namespace smarttransit
