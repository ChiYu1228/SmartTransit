#include "TransitApplication.h"
#include "Domain/Line/RoadNetwork.h"

#include <algorithm>
#include <set>

namespace smarttransit {

Response<RoadSegmentId> TransitApplication::addRoad(const RoadSegment& segment)
{
    if (!isAdmin()) return denied<RoadSegmentId>();
    auto draft = data_;
    RoadSegmentId id{draft.allocateId()};
    draft.roadSegments.insert(id, segment);
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<RoadSegmentId>(error);
    return ok(id);
}

Response<std::vector<RoadInfo>> TransitApplication::roads() const
{
    std::vector<RoadInfo> result;
    auto ids = data_.roadSegments.keys();
    std::sort(ids.begin(), ids.end());
    for (auto id : ids) result.push_back({id, *data_.roadSegments.find(id)});
    return ok(std::move(result));
}

Response<bool> TransitApplication::updateRoad(RoadSegmentId id, const RoadSegment& segment)
{
    if (!isAdmin()) return denied<bool>();
    const auto* old = data_.roadSegments.find(id);
    if (!old) return fail<bool>("路段不存在", StatusCode::NotFound);
    if (old->from != segment.from || old->to != segment.to) {
        return fail<bool>("路段方向和端点固定，改变走向请新建道路");
    }
    auto draft = data_;
    draft.roadSegments.update(id, segment);
    return done(data_.commit(draft));
}

Response<RoadPath> TransitApplication::splitRoad(RoadSegmentId id, StationNodeId via,
                                                 int metersToVia, int secondsToVia)
{
    if (!isAdmin()) return denied<RoadPath>();
    const auto* road = data_.roadSegments.find(id);
    if (!road) return fail<RoadPath>("路段不存在", StatusCode::NotFound);
    const auto* node = data_.stationNodes.find(via);
    if (!node || node->kind != NodeKind::Platform || via == road->from || via == road->to) {
        return fail<RoadPath>("请选择原路段中间的新站台");
    }
    if (metersToVia <= 0 || metersToVia >= road->distanceMeters ||
        secondsToVia <= 0 || secondsToVia >= road->baseTravelSeconds) {
        return fail<RoadPath>("新站台到起点的距离和时间必须在原路段范围内");
    }

    auto draft = data_;
    RoadSegmentId first{draft.allocateId()}, second{draft.allocateId()};
    draft.roadSegments.erase(id);
    draft.roadSegments.insert(first, {road->from, via, metersToVia, secondsToVia, road->name});
    draft.roadSegments.insert(second, {via, road->to, road->distanceMeters - metersToVia,
                                       road->baseTravelSeconds - secondsToVia, road->name});

    // 每次出现都按原顺序替换。各条线路仍保留原停靠名单。
    for (auto from : data_.routeEdges.keys()) {
        const auto& old = *data_.routeEdges.find(from);
        if (std::find(old.roads.begin(), old.roads.end(), id) == old.roads.end()) continue;
        RouteEdge updated{old.to, {}};
        for (auto key : old.roads) {
            if (key == id) {
                updated.roads.push_back(first);
                updated.roads.push_back(second);
            } else {
                updated.roads.push_back(key);
            }
        }
        draft.routeEdges.update(from, updated);
    }
    const auto error = data_.commit(draft);
    if (!error.empty()) return fail<RoadPath>(error);
    return ok(RoadPath{first, second});
}

Response<bool> TransitApplication::removeRoad(RoadSegmentId id)
{
    if (!isAdmin()) return denied<bool>();
    const auto* road = data_.roadSegments.find(id);
    if (!road) return fail<bool>("路段不存在", StatusCode::NotFound);
    if (!linesUsingRoad(id).data->empty()) return fail<bool>("请先调整仍使用此路段的线路", StatusCode::Conflict);
    auto draft = data_;
    draft.roadSegments.erase(id);
    for (auto point : {road->from, road->to}) {
        if (draft.stationNodes.find(point)->kind == NodeKind::RoadPoint && !draft.touchesRoad(point)) {
            draft.stationNodes.erase(point);
        }
    }
    return done(data_.commit(draft));
}

Response<RoadChoices> TransitApplication::roadChoices(StationNodeId from, StationNodeId to) const
{
    const auto* start = data_.stationNodes.find(from);
    const auto* end = data_.stationNodes.find(to);
    if (!start || !end || start->kind != NodeKind::Platform || end->kind != NodeKind::Platform) {
        return fail<RoadChoices>("请选择有效的起终站台");
    }
    auto result = RoadNetwork(data_).choices(from, to);
    if (result.paths.empty()) return fail<RoadChoices>("两站台之间没有连通道路", StatusCode::NoRoadPath);
    return ok(std::move(result));
}

Response<std::vector<LineSummary>> TransitApplication::linesUsingRoad(RoadSegmentId id) const
{
    if (!data_.roadSegments.contains(id)) {
        return fail<std::vector<LineSummary>>("路段不存在", StatusCode::NotFound);
    }
    std::set<LineId> ids;
    for (auto key : data_.routeEdges.keys()) {
        const auto& path = data_.routeEdges.find(key)->roads;
        if (std::find(path.begin(), path.end(), id) == path.end()) continue;
        const auto& stop = *data_.lineStops.find(key);
        ids.insert(data_.patterns.find(stop.patternId)->lineId);
    }
    return ok(summaries({ids.begin(), ids.end()}));
}

} // namespace smarttransit
