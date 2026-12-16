#include "PassengerNetwork.h"

#include <algorithm>

namespace smarttransit {

PassengerNetwork::PassengerNetwork(const TransitTables& data, bool useTimetable)
{
    buildRides(data);
    buildWalks(data);
    if (useTimetable) buildTimetable(data);
}

void PassengerNetwork::buildRides(const TransitTables& data)
{
    for (auto station : data.stations.keys()) {
        stations_.insert(station, rides_.addVertex(station));
    }

    auto patterns = data.operations.timelines.keys();
    std::sort(patterns.begin(), patterns.end());
    for (auto id : patterns) {
        const auto& points = data.operations.timelines.find(id)->points;
        std::size_t from = 0;
        for (std::size_t to = 1; to < points.size(); ++to) {
            const auto& a = points[from].point;
            const auto& b = points[to].point;
            // 快线经过但不停靠的道路点只贡献时间。临时维修的计划停靠仍需保留。
            if (!b.stopId.isValid()) continue;
            const auto source = data.stationNodes.find(a.nodeId)->stationId;
            const auto target = data.stationNodes.find(b.nodeId)->stationId;
            TransitEdge edge{id, a.stopId, b.stopId, a.offsetSeconds,
                             b.offsetSeconds - a.offsetSeconds, to + 1 == points.size()};
            rides_.addEdge(*stations_.find(source), *stations_.find(target), edge);
            from = to;
        }
    }
}

void PassengerNetwork::buildWalks(const TransitTables& data)
{
    for (auto node : data.stationNodes.keys()) {
        if (data.isNodeOpen(node)) nodes_.insert(node, walks_.addVertex(node));
    }
    auto ids = data.walkingEdges.keys();
    std::sort(ids.begin(), ids.end());
    for (auto id : ids) {
        const auto& walk = *data.walkingEdges.find(id);
        auto from = nodes_.find(walk.from);
        auto to = nodes_.find(walk.to);
        if (from && to) walks_.addEdge(*from, *to, id);
    }
}

void PassengerNetwork::buildTimetable(const TransitTables& data)
{
    const auto& trips = data.operations.departures;
    for (auto id : trips.keys()) {
        const auto& trip = *trips.find(id);
        if (trip.departure) {  // 已包含早发和延误，取消班次没有实际发车时刻
            timetable_[trip.patternId].push_back({id, *trip.departure});
        }
    }
    for (auto& entry : timetable_) {
        auto& list = entry.second;
        std::sort(list.begin(), list.end(), [](const Departure& a, const Departure& b) {
            if (a.time != b.time) return a.time < b.time;
            return a.tripId < b.tripId;
        });
    }
}

const std::list<PassengerNetwork::RideGraph::Arc>& PassengerNetwork::ridesFrom(StationId station) const
{
    static const std::list<RideGraph::Arc> empty;
    auto index = stations_.find(station);
    return index ? rides_.outgoing(*index) : empty;
}

const std::list<PassengerNetwork::WalkGraph::Arc>& PassengerNetwork::walksFrom(StationNodeId node) const
{
    static const std::list<WalkGraph::Arc> empty;
    auto index = nodes_.find(node);
    return index ? walks_.outgoing(*index) : empty;
}

std::optional<Departure> PassengerNetwork::nextDeparture(const TransitEdge& edge,
                                                          std::int64_t ready) const
{
    auto it = timetable_.find(edge.patternId);
    if (it == timetable_.end()) return std::nullopt;
    const auto& list = it->second;

    // 各班次沿同一条路径的行驶用时相同。二分找第一趟到本站时刻 >= ready 的车。
    std::size_t left = 0, right = list.size();
    while (left < right) {
        const auto mid = left + (right - left) / 2;
        if (list[mid].time + edge.offsetSeconds < ready) left = mid + 1;
        else right = mid;
    }
    if (left == list.size()) return std::nullopt;
    return Departure{list[left].tripId, list[left].time + edge.offsetSeconds};
}

} // namespace smarttransit
