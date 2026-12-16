#pragma once

#include <SmartTransit/DTO/Operation.h>
#include <SmartTransit/Types/Response.h>

#include <optional>
#include <vector>

namespace smarttransit::desktop {

struct DiagramPoint {
    double x;
    double y;
};

// 只做折线插值。坐标由前端按全线图点序提供，交给 CDC 前再取整。
inline std::optional<DiagramPoint> vehiclePoint(const Response<RouteProfile>& route,
                                                 const std::vector<DiagramPoint>& points,
                                                 const Response<TripPosition>& position)
{
    if (!route.ok() || !position.ok() || route.version != position.version) return std::nullopt;
    const auto& car = *position.data;
    if (route.data->patternId != car.patternId || route.data->points.size() != points.size() ||
        !car.pointIndex || *car.pointIndex >= points.size()) return std::nullopt;

    const auto i = *car.pointIndex;
    const auto& a = points[i];
    if (i + 1 == points.size() || car.progress == 0) return a;
    const auto& b = points[i + 1];
    return DiagramPoint{a.x + (b.x - a.x) * car.progress,
                        a.y + (b.y - a.y) * car.progress};
}

} // namespace smarttransit::desktop
