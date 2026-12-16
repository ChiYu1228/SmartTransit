#include "StationService.h"

#include <algorithm>
#include <set>

namespace smarttransit {

std::string StationService::addStation(StationId id, const std::string& name)
{
    auto draft = data_;
    if (!draft.stations.insert(id, {name})) return "站点编号已存在";
    if (id.value >= draft.nextId) draft.nextId = std::uint64_t(id.value) + 1;
    return data_.commit(draft);
}

std::optional<Station> StationService::findStation(StationId id) const
{
    const auto* station = data_.stations.find(id);
    if (!station) return std::nullopt;
    return *station;
}

std::vector<StationId> StationService::searchStations(const std::string& keyword) const
{
    std::vector<StationId> result;
    for (auto id : data_.stations.keys()) {
        if (data_.stations.find(id)->name.find(keyword) != std::string::npos) {
            result.push_back(id);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<LineId> StationService::linesAt(StationId id, bool openStopsOnly) const
{
    // 一条线路上下行或多次停靠同一站点，只列一次。
    std::set<LineId> lines;
    for (auto stopId : data_.lineStops.keys()) {
        const auto& stop = *data_.lineStops.find(stopId);
        const auto* node = data_.stationNodes.find(stop.nodeId);
        if (!node || node->stationId != id) continue;
        if (openStopsOnly && !isStopOpen(stopId)) continue;
        const auto* pattern = data_.patterns.find(stop.patternId);
        if (pattern) lines.insert(pattern->lineId);
    }
    return {lines.begin(), lines.end()};
}

std::string StationService::renameStation(StationId id, const std::string& name)
{
    auto station = findStation(id);
    if (!station) return "站点不存在";
    station->name = name;
    auto draft = data_;
    draft.stations.update(id, *station);
    return data_.commit(draft);
}

std::string StationService::setStationMaintenance(StationId id, bool closed)
{
    auto station = findStation(id);
    if (!station) return "站点不存在";
    if (station->underMaintenance == closed) return {};
    station->underMaintenance = closed;
    auto draft = data_;
    draft.stations.update(id, *station);
    return data_.commit(draft);
}

std::string StationService::setPlatformMaintenance(StationNodeId id, bool closed)
{
    const auto* node = data_.stationNodes.find(id);
    if (!node || node->kind != NodeKind::Platform) return "请选择已有站台";
    if (node->underMaintenance == closed) return {};
    auto platform = *node;
    platform.underMaintenance = closed;
    auto draft = data_;
    draft.stationNodes.update(id, platform);
    return data_.commit(draft);
}

bool StationService::isNodeOpen(StationNodeId id) const
{
    return data_.isNodeOpen(id);
}

// 只判断能否上下客。车上乘客仍可沿 routeEdges 经过维修站台。
bool StationService::isStopOpen(LineStopId id) const
{
    const auto* stop = data_.lineStops.find(id);
    return stop && isNodeOpen(stop->nodeId);
}

bool StationService::isWalkOpen(WalkingEdgeId id) const
{
    const auto* walk = data_.walkingEdges.find(id);
    return walk && isNodeOpen(walk->from) && isNodeOpen(walk->to);
}

} // namespace smarttransit
