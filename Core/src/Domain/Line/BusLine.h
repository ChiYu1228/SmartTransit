#pragma once

#include <SmartTransit/DTO/Line.h>

#include <string>

namespace smarttransit {

struct BusLine {
    std::string number;  // 对外显示的路号，如 101、夜1
    int fareCents = 0;   // 单次上车票价，单位为分
};

// 一条线路可以有多条独立运行路径，各自维护站序。
struct RoutePattern {
    LineId lineId;
    RouteDirection direction = RouteDirection::Outbound;

    bool isLoop() const
    {
        return direction == RouteDirection::Loop ||
               direction == RouteDirection::InnerLoop ||
               direction == RouteDirection::OuterLoop;
    }
};

// 一次停靠对应一个 LineStopId。再次经过同一站台时另建一条记录。
struct LineStop {
    RoutePatternId patternId;
    StationNodeId nodeId;
    int sequence = 0;  // 在本路径中从 1 连续编号
};

// 本表以出发停靠记录的 LineStopId 为主键，终点也是停靠记录。
struct RouteEdge {
    LineStopId to;
    RoadPath roads;  // 按实际行驶顺序引用路段，距离和时间查询时汇总
};

} // namespace smarttransit
