#include "JourneyPlanner.h"
#include "DataStructure/ArrayDeque.hpp"

#include <algorithm>

namespace smarttransit {

JourneyPoint JourneyPlanner::point(StationNodeId id, LineStopId stop) const
{
    const auto& node = *data_.stationNodes.find(id);
    const auto& station = *data_.stations.find(node.stationId);
    return {node.stationId, id, stop, station.name, node.name, data_.isNodeOpen(id)};
}

Journey JourneyPlanner::restore(std::size_t index) const
{
    const auto& last = states_[index];
    Journey result;
    result.totalSeconds = last.time - query_.departure.value_or(0);
    result.walkMeters = last.walkMeters;
    result.transfers = last.transfers();
    result.cost = cost(last);
    if (query_.departure) result.arrival = last.time;

    // 沿前驱逆序回溯，每次头插。再从队首取出时正好是乘客的出行顺序。
    ArrayDeque<std::size_t> path;
    while (states_[index].previous) {
        path.pushFront(index);
        index = *states_[index].previous;
    }

    while (!path.empty()) {
        const auto& step = states_[path.popFront()];
        const auto& before = states_[*step.previous];
        if (step.walkId.isValid()) {
            const auto& walk = *data_.walkingEdges.find(step.walkId);
            auto& leg = result.legs.emplace_back();
            leg.kind = LegKind::Walk;
            leg.walkId = step.walkId;
            leg.name = walk.name;
            leg.durationSeconds = walk.walkSeconds;
            leg.distanceMeters = walk.distanceMeters;
            leg.points = {point(walk.from), point(walk.to)};
            result.walkSeconds += walk.walkSeconds;
            continue;
        }

        // 以实际的上车动作为界。原车继续行驶时只追加途经站，不能按路号合并换车。
        if (step.boardings > before.boardings) {
            auto& leg = result.legs.emplace_back();
            leg.patternId = data_.lineStops.find(step.fromStop)->patternId;
            leg.lineId = data_.patterns.find(leg.patternId)->lineId;
            leg.name = data_.lines.find(leg.lineId)->number;
            leg.tripId = step.tripId;
            leg.waitSeconds = step.waitSeconds;
            leg.points.push_back(point(before.nodeId, step.fromStop));
            result.waitSeconds += step.waitSeconds;
        }
        const auto& edge = *data_.routeEdges.find(step.fromStop);
        const auto travel = step.time - before.time - step.waitSeconds;
        auto& leg = result.legs.back();
        leg.points.push_back(point(step.nodeId, edge.to));
        leg.durationSeconds += travel;
        leg.distanceMeters += data_.describeRoads(edge.roads).distanceMeters;
        result.rideSeconds += travel;
    }
    return result;
}

std::vector<Journey> JourneyPlanner::results() const
{
    std::vector<Journey> plans;
    for (auto id : destinations_) {
        if (states_[id].active) plans.push_back(restore(id));
    }
    // 同分时依次比较实际耗时、换乘次数和步行距离，顺序不随哈希桶改变。
    std::stable_sort(plans.begin(), plans.end(), [](const Journey& a, const Journey& b) {
        if (a.cost != b.cost) return a.cost < b.cost;
        if (a.totalSeconds != b.totalSeconds) return a.totalSeconds < b.totalSeconds;
        if (a.transfers != b.transfers) return a.transfers < b.transfers;
        return a.walkMeters < b.walkMeters;
    });
    return plans;
}

} // namespace smarttransit
