#pragma once

#include <SmartTransit/Types/Id.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace smarttransit {

enum class NodeKind {
    Platform, EntranceExit, Junction,
    RoadPoint  // 撤站后仍被道路引用的途经点，不能上下客
};

struct StationInfo {
    StationId id;
    std::string name;
    bool underMaintenance;
};

struct NodeInfo {
    StationNodeId id;
    StationId stationId;
    NodeKind kind;
    std::string name;
    bool underMaintenance;
    bool open;  // 同时考虑整站和该节点的状态
};

struct WalkingEdge {
    StationNodeId from;
    StationNodeId to;
    std::string name;
    int distanceMeters = 0;
    int walkSeconds = 0;
};

struct WalkInfo {
    WalkingEdgeId id;
    WalkingEdge edge;
    bool open;
};

// 两个方向分别登记。平行道路可用不同的名称区分。
struct RoadSegment {
    StationNodeId from;
    StationNodeId to;
    int distanceMeters = 0;
    int baseTravelSeconds = 0;
    std::string name = {};
};

struct RoadInfo {
    RoadSegmentId id;
    RoadSegment segment;
};

using RoadPath = std::vector<RoadSegmentId>;

struct RoadChoice {
    RoadPath roads;
    std::int64_t distanceMeters = 0;
    std::int64_t baseTravelSeconds = 0;
};

struct RoadChoices {
    std::vector<RoadChoice> paths;
    bool more = false;
};

// 只有取消首末站时才允许截短普通路径。0 表示顺延到相邻保留站。
struct NewEndpoints {
    LineStopId first;
    LineStopId last;
};

using EndpointChoices = std::map<RoutePatternId, NewEndpoints>;

struct PathChange {
    RoutePatternId patternId;
    std::vector<LineStopId> before;
    std::vector<LineStopId> after;
};

struct RemovalInfo {
    std::uint64_t ticket;
    std::vector<PathChange> paths;
};

} // namespace smarttransit
