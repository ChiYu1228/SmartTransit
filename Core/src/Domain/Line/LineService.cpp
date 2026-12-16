#include "LineService.h"

#include "RoadNetwork.h"
#include <algorithm>

namespace smarttransit {

LineDraft LineService::edit(LineId id) const
{
    LineDraft result;
    result.version = data_.version;
    result.id = id;
    if (!id.isValid()) return result;

    const auto& line = *data_.lines.find(id);
    result.number = line.number;
    result.fareCents = line.fareCents;
    auto patterns = data_.patterns.keys();
    std::sort(patterns.begin(), patterns.end());
    for (auto key : patterns) {
        const auto& row = *data_.patterns.find(key);
        if (row.lineId != id) continue;
        PatternDraft pattern{row.direction, {}, key};
        for (auto stopId : data_.lineStops.keys()) {
            const auto& stop = *data_.lineStops.find(stopId);
            if (stop.patternId != key) continue;
            const auto* edge = data_.routeEdges.find(stopId);
            pattern.stops.push_back({stop.nodeId, edge ? edge->roads : RoadPath{}, stopId});
        }
        std::sort(pattern.stops.begin(), pattern.stops.end(), [this](const StopDraft& a, const StopDraft& b) {
            return data_.lineStops.find(a.id)->sequence < data_.lineStops.find(b.id)->sequence;
        });
        result.patterns.push_back(std::move(pattern));
    }
    return result;
}

LineInfo LineService::describe(LineId id) const
{
    const auto form = edit(id);
    LineInfo result{{id, form.number, form.fareCents}, {}};
    for (const auto& path : form.patterns) {
        PatternInfo pattern{path.id, path.direction, {}};
        for (const auto& stop : path.stops) {
            const auto& node = *data_.stationNodes.find(stop.nodeId);
            const auto& station = *data_.stations.find(node.stationId);
            auto interval = data_.describeRoads(stop.roads);
            pattern.distanceMeters += interval.distanceMeters;
            pattern.baseTravelSeconds += interval.baseTravelSeconds;
            pattern.stops.push_back({stop.id, node.stationId, stop.nodeId, station.name, node.name,
                                     data_.isNodeOpen(stop.nodeId), std::move(interval)});
        }
        result.patterns.push_back(std::move(pattern));
    }
    return result;
}

// 只清理线路自己拥有的停靠和区间，不删除共享道路和站台。
void LineService::erase(TransitTables& draft, LineId id)
{
    for (auto key : draft.lineStops.keys()) {
        auto patternId = draft.lineStops.find(key)->patternId;
        if (draft.patterns.find(patternId)->lineId == id) {
            draft.routeEdges.erase(key);
            draft.lineStops.erase(key);
        }
    }
    for (auto key : draft.patterns.keys()) {
        if (draft.patterns.find(key)->lineId == id) draft.patterns.erase(key);
    }
    draft.lines.erase(id);
}

Response<LineId> LineService::prepare(const LineDraft& input, TransitTables& draft) const
{
    const auto fail = [this](const std::string& message, StatusCode code = StatusCode::InvalidArgument) {
        return Response<LineId>{code, message, std::nullopt, data_.version};
    };
    if (input.version != data_.version) return fail("数据已变化，请重新读取线路", StatusCode::Conflict);
    if (input.patterns.empty()) return fail("一条线路至少需要一个运行方向");

    LineId lineId = input.id;
    if (lineId.isValid()) {
        if (!data_.lines.contains(lineId)) return fail("线路不存在", StatusCode::NotFound);
        erase(draft, lineId);
    } else {
        lineId = LineId{draft.allocateId()};
    }
    if (!draft.lines.insert(lineId, {input.number, input.fareCents})) return fail("线路编号冲突");

    RoadNetwork network(data_);
    for (const auto& path : input.patterns) {
        if (path.stops.size() < 2) return fail("每个方向至少需要两次停靠");
        RoutePatternId patternId = path.id;
        if (patternId.isValid()) {
            const auto* old = data_.patterns.find(patternId);
            if (!old || old->lineId != lineId) return fail("运行路径不属于当前线路");
        } else {
            patternId = RoutePatternId{draft.allocateId()};
        }
        RoutePattern pattern{lineId, path.direction};
        if (!draft.patterns.insert(patternId, pattern)) return fail("运行路径编号重复");

        // 先确定本方向所有停靠编号，环线最后一站才能引用首站。
        std::vector<LineStopId> order;
        for (const auto& stop : path.stops) {
            const auto* node = data_.stationNodes.find(stop.nodeId);
            if (!node || node->kind != NodeKind::Platform) return fail("停靠位置必须是已有站台");
            LineStopId key = stop.id;
            if (key.isValid()) {
                const auto* old = data_.lineStops.find(key);
                if (!old || old->patternId != patternId) return fail("停靠记录不属于当前运行路径");
            } else {
                key = LineStopId{draft.allocateId()};
            }
            order.push_back(key);
            if (!draft.lineStops.insert(key, {patternId, stop.nodeId, static_cast<int>(order.size())})) {
                return fail("重复使用同一个停靠编号，重复经过同站时应新建停靠");
            }
        }

        for (std::size_t i = 0; i < order.size(); ++i) {
            RoadPath roads = path.stops[i].roads;
            if (!pattern.isLoop() && i + 1 == order.size()) {
                if (!roads.empty()) return fail("普通线路的末站不能有出发路段");
                break;
            }
            const auto next = (i + 1) % order.size();
            if (roads.empty()) {
                const auto from = path.stops[i].nodeId;
                const auto to = path.stops[next].nodeId;
                const auto choices = network.choices(from, to, 1);
                const auto pair = "站台 #" + std::to_string(from.value) + " → #" + std::to_string(to.value);
                if (choices.paths.empty()) return fail(pair + " 没有连通道路", StatusCode::NoRoadPath);
                if (choices.more) return fail(pair + " 有多条道路，请选择行驶路线", StatusCode::AmbiguousRoadPath);
                roads = choices.paths.front().roads;
            }
            draft.routeEdges.insert(order[i], {order[next], std::move(roads)});
        }
    }
    for (auto id : data_.servicePlans.keys()) {
        if (!draft.patterns.contains(data_.servicePlans.find(id)->patternId)) {
            return fail("仍有运营计划使用要删除的运行路径", StatusCode::Conflict);
        }
    }
    return {StatusCode::Ok, {}, lineId, data_.version};
}

} // namespace smarttransit
