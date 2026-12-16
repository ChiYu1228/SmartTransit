#include "JourneyPlanner.h"

#include <algorithm>
#include <limits>

namespace smarttransit {
namespace {

struct RouteWeights {
    double time;       // 每分钟
    double transfer;   // 每换乘一次
    double walk;       // 每步行 100 米
};

RouteWeights weightsFor(RoutePreference preference)
{
    switch (preference) {
    case RoutePreference::Fastest:        return {1, 0, 0};
    case RoutePreference::FewerTransfers: return {1, 15, 0.5};
    case RoutePreference::LessWalking:    return {1, 2, 5};
    default:                              return {1, 5, 1};
    }
}

// 只选站点时允许本站任一开放站台。指定入口、站台等节点时必须精确匹配。
bool matchesEndpoint(const TransitTables& data, StationNodeId id, StationId station, StationNodeId exact)
{
    const auto& node = *data.stationNodes.find(id);
    if (node.stationId != station || !data.isNodeOpen(id)) return false;
    return exact.isValid() ? id == exact : node.kind == NodeKind::Platform;
}

// 在相同的后续选择下，a 能代替 b 的条件是所有指标都不差。完全相同也只留一份。
// 途中用上车次数区分“还没上过车”和“下一次上车算换乘”。终点只看实际换乘次数。
bool dominates(const SearchState& a, const SearchState& b, bool destination)
{
    if (a.time > b.time || a.walkMeters > b.walkMeters) return false;
    if (destination) return a.transfers() <= b.transfers();
    return a.boardings <= b.boardings;
}

} // namespace

JourneyPlanner::JourneyPlanner(const TransitTables& data, const JourneyQuery& query)
    : data_(data), query_(query), network_(data, query.departure.has_value())
{
}

double JourneyPlanner::cost(const SearchState& state) const
{
    const auto weights = weightsFor(query_.preference);
    const auto elapsed = state.time - query_.departure.value_or(0);
    // 先统一为十分之一秒再换算成分钟，让同分方案不受分别除以 60 和 100 的尾差影响。
    const double elapsedCost = weights.time * static_cast<double>(elapsed) * 10;
    const double transfers = weights.transfer * state.transfers() * 600;
    const double walking = weights.walk * static_cast<double>(state.walkMeters) * 6;
    return (elapsedCost + transfers + walking) / 600;
}

// 多标签松弛。先按节点分组，再比较能否继续坐同一条路径的车。
// 各班次共用区间用时，较早到达同一停靠的原车也能较早到达后续各站。
void JourneyPlanner::relax(const SearchState& candidate)
{
    const bool destination = matchesEndpoint(data_, candidate.nodeId, query_.to, query_.toNode);
    auto& group = destination ? destinations_ : labels_[candidate.nodeId];
    for (auto index : group) {
        auto& old = states_[index];
        if (!old.active) continue;
        if (!destination && old.continueAt != candidate.continueAt) continue;
        if (dominates(old, candidate, destination)) return;
        if (dominates(candidate, old, destination)) old.active = false;
    }

    const auto index = states_.size();
    states_.pushBack(candidate);
    group.push_back(index);
    if (!destination) pending_.push({cost(candidate), index});
}

void JourneyPlanner::expand(std::size_t index)
{
    // relax 会向顺序表追加标签，这里取副本，避免扩容后旧引用失效。
    const auto current = states_[index];
    const auto station = data_.stationNodes.find(current.nodeId)->stationId;
    const bool open = data_.isNodeOpen(current.nodeId);
    const auto latest = (std::numeric_limits<std::int64_t>::max)();

    // 1. 走通道。换站台需要真实的步行时间，不能因为同属一站就直接换车。
    if (open) {
        for (const auto& arc : network_.walksFrom(current.nodeId)) {
            const auto& walk = *data_.walkingEdges.find(arc.data);
            if (current.time > latest - walk.walkSeconds) continue;
            SearchState next;
            next.previous = index;
            next.walkId = arc.data;
            next.nodeId = walk.to;
            next.time = current.time + walk.walkSeconds;
            next.walkMeters = current.walkMeters + walk.distanceMeters;
            next.boardings = current.boardings;
            relax(next);
        }
    }

    // 2. 沿站点的出边乘车。只有当前站台对应的边才允许上车。
    for (const auto& arc : network_.ridesFrom(station)) {
        const auto& edge = arc.data;
        if (data_.lineStops.find(edge.fromStop)->nodeId != current.nodeId) continue;
        const bool stay = current.continueAt == edge.fromStop;
        if (!stay && !open) continue;

        // 继续坐原车不增加换乘和等待。换车时用实际时刻赶车，不能把偏好惩罚加到钟上。
        Departure leave{stay ? current.tripId : TripId{}, current.time};
        if (!stay && query_.departure) {
            auto service = network_.nextDeparture(edge, current.time);
            if (!service) continue;
            leave = *service;
        }
        if (leave.time > latest - edge.travelSeconds) continue;

        SearchState next;
        next.previous = index;
        next.fromStop = edge.fromStop;
        next.nodeId = data_.lineStops.find(edge.toStop)->nodeId;
        next.tripId = leave.tripId;
        next.time = leave.time + edge.travelSeconds;
        next.waitSeconds = leave.time - current.time;
        next.walkMeters = current.walkMeters;
        next.boardings = current.boardings + (stay ? 0 : 1);

        // 有时刻表时一趟环线只运行一圈。单看线路走向时允许沿环线跨过首站。
        if (!edge.terminal || (!query_.departure && data_.patterns.find(edge.patternId)->isLoop())) {
            next.continueAt = edge.toStop;
        }
        relax(next);
    }
}

std::vector<Journey> JourneyPlanner::search()
{
    auto nodes = data_.stationNodes.keys();
    std::sort(nodes.begin(), nodes.end());
    for (auto id : nodes) {
        if (!matchesEndpoint(data_, id, query_.from, query_.fromNode)) continue;
        SearchState start;
        start.nodeId = id;
        start.time = query_.departure.value_or(0);
        relax(start);
    }

    // 不用 visited[站点]。保留有不同优势的到达方式，直到所有候选都已处理。
    while (!pending_.empty()) {
        const auto item = pending_.pop();
        if (states_[item.index].active) expand(item.index);
    }
    return results();
}

} // namespace smarttransit
