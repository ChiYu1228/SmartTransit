#include "OperationIndex.h"
#include "Domain/TransitTables.h"

namespace smarttransit {

void OperationIndex::addPattern(const TransitTables& data, RoutePatternId id,
                                const SeqList<LineStopId>& order)
{
    TripTimeline timeline;
    auto& points = timeline.points;
    std::int64_t seconds = 0;
    std::int64_t meters = 0;

    // 每条物理道路贡献一个起点，时间和里程均是到达该点之前的累计值。
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto* edge = data.routeEdges.find(order[i]);
        if (!edge) break;  // 普通路径的终点在循环后单独加入
        bool first = true;
        for (auto roadId : edge->roads) {
            const auto& road = *data.roadSegments.find(roadId);
            const auto& node = *data.stationNodes.find(road.from);
            // 快线经过站台时也显示站名。撤站后保留的道路途经点才使用节点名。
            const auto& name = node.stationId.isValid() ? data.stations.find(node.stationId)->name : node.name;
            RoutePoint p{road.from, first ? order[i] : LineStopId{}, roadId, name,
                         first && data.isNodeOpen(road.from), seconds, meters};
            points.pushBack({p, i});
            seconds += road.baseTravelSeconds;
            meters += road.distanceMeters;
            first = false;
        }
    }

    // 环线还要画回首站的最后一段，一趟定义为跑完一圈。
    const auto last = data.patterns.find(id)->isLoop() ? 0 : order.size() - 1;
    const auto terminal = data.lineStops.find(order[last])->nodeId;
    const auto station = data.stationNodes.find(terminal)->stationId;
    points.pushBack({{terminal, order[last], {}, data.stations.find(station)->name,
                      data.isNodeOpen(terminal), seconds, meters}, last});

    // 从后往前记录下一开放站，位置刷新时不必逐个跳过维修站或快线途经点。
    std::size_t next = points.size();
    for (std::size_t i = points.size(); i > 0; --i) {
        points[i - 1].nextOpen = next;
        if (points[i - 1].point.open) next = i - 1;
    }
    timelines.insert(id, std::move(timeline));
}

TripPosition TripTimeline::locate(const TripInfo& trip, std::int64_t now) const
{
    TripPosition result;
    result.tripId = trip.id;
    result.patternId = trip.patternId;
    if (!trip.departure) {
        result.state = TripState::Cancelled;
        return result;
    }
    const auto elapsed = now - *trip.departure;
    std::size_t next = points.size();
    if (elapsed < 0) {
        result.state = TripState::Waiting;
        result.pointIndex = 0;
        next = points[0].point.open ? 0 : points[0].nextOpen;
    } else {
        // 找第一个累计时间大于 elapsed 的点。左侧就是车辆已到达的最后一个点。
        std::size_t left = 0, right = points.size();
        while (left < right) {
            const auto mid = left + (right - left) / 2;
            if (points[mid].point.offsetSeconds <= elapsed) left = mid + 1;
            else right = mid;
        }
        const auto index = left - 1;
        const auto& current = points[index].point;
        result.pointIndex = index;
        result.stopIndex = points[index].stopIndex;
        result.roadId = current.roadId;
        result.distanceMeters = static_cast<double>(current.distanceMeters);
        next = points[index].nextOpen;

        if (index + 1 == points.size()) {
            result.state = TripState::Finished;
        } else if (elapsed == current.offsetSeconds) {
            result.state = current.open ? TripState::AtStop : TripState::Passing;
        } else {
            result.state = TripState::InTransit;
            const auto& end = points[index + 1].point;
            result.progress = static_cast<double>(elapsed - current.offsetSeconds) /
                              static_cast<double>(end.offsetSeconds - current.offsetSeconds);
            result.distanceMeters += result.progress * static_cast<double>(end.distanceMeters - current.distanceMeters);
        }
    }
    if (next < points.size()) {
        const auto& p = points[next].point;
        result.nextStop = Arrival{p.stopId, p.nodeId, p.name, *trip.departure + p.offsetSeconds};
    }
    return result;
}

} // namespace smarttransit
