#pragma once

#include <cstddef>
#include <cstdint>

namespace smarttransit {

// Tag 只区分编号的类型，防止把线路编号当作站点编号使用。
template <typename Tag>
struct Id {
    std::uint32_t value = 0;  // 0 表示未分配

    Id() = default;
    explicit Id(std::uint32_t number) : value(number) {}

    bool isValid() const { return value != 0; }

    bool operator==(Id other) const { return value == other.value; }
    bool operator!=(Id other) const { return value != other.value; }
    bool operator<(Id other) const  { return value < other.value; }
    bool operator>(Id other) const  { return value > other.value; }
    bool operator<=(Id other) const { return value <= other.value; }
    bool operator>=(Id other) const { return value >= other.value; }
};

// 编号提供原始哈希值，哈希表根据自己的桶数取余。
template <typename Tag>
std::size_t hashId(const Id<Tag>& id)
{
    return id.value;
}

using StationId = Id<struct StationTag>;
using StationNodeId = Id<struct StationNodeTag>;
using WalkingEdgeId = Id<struct WalkingEdgeTag>;
using RoadSegmentId = Id<struct RoadSegmentTag>;
using LineId = Id<struct LineTag>;
using RoutePatternId = Id<struct RoutePatternTag>;
using LineStopId = Id<struct LineStopTag>;
using VehicleId = Id<struct VehicleTag>;
using ServicePlanId = Id<struct ServicePlanTag>;
using ServicePeriodId = Id<struct ServicePeriodTag>;
using TripId = Id<struct TripTag>;
using RunRecordId = Id<struct RunRecordTag>;

} // namespace smarttransit
