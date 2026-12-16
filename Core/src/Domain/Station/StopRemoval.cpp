#include "StationService.h"

#include <algorithm>
#include <set>
#include <utility>

namespace smarttransit {
namespace {

// 新首末站必须是这条路径上保留的停靠记录，不能越过另一端或改变原有方向。
std::string trimEnds(PathChange& path, const NewEndpoints& ends, bool loop)
{
    auto& kept = path.after;
    if (kept.empty()) return "调整后至少需要两次停靠";
    if (loop) return "环线按原方向闭合，不能截短首末站";
    if (ends.first.isValid()) {
        if (kept.front() == path.before.front()) return "原起点仍在路径上";
        auto it = std::find(kept.begin(), kept.end(), ends.first);
        if (it == kept.end()) return "新起点必须是本路径保留的停靠记录";
        kept.erase(kept.begin(), it);
    }
    if (ends.last.isValid()) {
        if (kept.back() == path.before.back()) return "原终点仍在路径上";
        auto it = std::find(kept.begin(), kept.end(), ends.last);
        if (it == kept.end()) return "新终点必须在新起点之后且属于本路径";
        kept.erase(it + 1, kept.end());
    }
    return {};
}

// 只在副本里重建受影响的路径。编号保持不变，连续撤销多次停靠也只重排一次。
std::string rebuildPath(const TransitTables& original, TransitTables& draft, const PathChange& path)
{
    const auto& kept = path.after;
    if (kept.size() < 2) return "调整后至少需要两次停靠";
    const bool loop = original.patterns.find(path.patternId)->isLoop();
    for (auto id : path.before) {
        draft.lineStops.erase(id);
        draft.routeEdges.erase(id);
    }

    for (std::size_t i = 0; i < kept.size(); ++i) {
        auto from = kept[i];
        auto stop = *original.lineStops.find(from);
        stop.sequence = static_cast<int>(i + 1);
        draft.lineStops.insert(from, stop);
        if (!loop && i + 1 == kept.size()) break;

        // 车辆沿原道路行驶。按顺序拼接旧区间的引用，保留对共享道路的关联。
        const auto to = kept[(i + 1) % kept.size()];
        RouteEdge merged{to, {}};
        auto current = from;
        while (current != to) {
            const auto& edge = *original.routeEdges.find(current);
            merged.roads.insert(merged.roads.end(), edge.roads.begin(), edge.roads.end());
            current = edge.to;
        }
        draft.routeEdges.insert(from, merged);
    }
    return {};
}

} // namespace

std::string StationService::previewRemoveStation(StationId id, const EndpointChoices& choices)
{
    if (!id.isValid()) {
        cancelRemoval();
        return "站点编号无效";
    }
    return prepareRemoval(id, {}, choices);
}

std::string StationService::previewCancelStop(LineStopId id, const EndpointChoices& choices)
{
    return prepareRemoval({}, id, choices);
}

std::string StationService::prepareRemoval(StationId station, LineStopId stop,
                                           const EndpointChoices& choices)
{
    pending_.reset();
    const auto error = data_.validate();
    if (!error.empty()) return error;

    std::set<StationNodeId> nodes;
    if (station.isValid()) {
        if (!data_.stations.contains(station)) return "站点不存在";
        for (auto id : data_.stationNodes.keys()) {
            if (data_.stationNodes.find(id)->stationId == station) nodes.insert(id);
        }
    } else if (!data_.lineStops.contains(stop)) {
        return "停靠记录不存在";
    }

    // 全站撤销可能影响多条线路和多个方向，也可能在同一路径中命中多次。
    std::set<LineStopId> removed;
    std::set<RoutePatternId> affected;
    std::map<RoutePatternId, std::vector<LineStopId>> groups;
    for (auto id : data_.lineStops.keys()) {
        const auto& row = *data_.lineStops.find(id);
        if (id == stop || nodes.count(row.nodeId)) {
            removed.insert(id);
            affected.insert(row.patternId);
        }
        groups[row.patternId].push_back(id);
    }
    for (const auto& choice : choices) {
        if (!affected.count(choice.first)) return "指定了未受影响的运行路径";
    }

    RemovalPreview plan{data_, {}};
    for (auto patternId : affected) {
        auto& order = groups[patternId];
        std::sort(order.begin(), order.end(), [this](LineStopId a, LineStopId b) {
            return data_.lineStops.find(a)->sequence < data_.lineStops.find(b)->sequence;
        });

        PathChange path{patternId, order, {}};
        for (auto id : order) {
            if (!removed.count(id)) path.after.push_back(id);
        }
        const std::string prefix = "运行路径 #" + std::to_string(path.patternId.value) + " ";
        auto choice = choices.find(path.patternId);
        if (choice != choices.end()) {
            const bool loop = data_.patterns.find(path.patternId)->isLoop();
            auto issue = trimEnds(path, choice->second, loop);
            if (!issue.empty()) return prefix + issue;
        }
        auto issue = rebuildPath(data_, plan.tables, path);
        if (!issue.empty()) return prefix + issue;
        plan.paths.push_back(std::move(path));
    }

    if (station.isValid()) {
        for (auto id : data_.walkingEdges.keys()) {
            const auto& edge = *data_.walkingEdges.find(id);
            if (nodes.count(edge.from) || nodes.count(edge.to)) plan.tables.walkingEdges.erase(id);
        }
        for (auto id : nodes) {
            if (data_.touchesRoad(id)) {
                // 撤掉客运功能，但保留路段间的连接点，其他线路仍可经过。
                const auto& name = data_.stationNodes.find(id)->name;
                plan.tables.stationNodes.update(id, {{}, NodeKind::RoadPoint, name});
            } else {
                plan.tables.stationNodes.erase(id);
            }
        }
        plan.tables.stations.erase(station);
    }

    auto issue = plan.tables.validate();
    if (!issue.empty()) return issue;
    pending_ = std::move(plan);
    return {};
}

const RemovalPreview* StationService::preview() const
{
    if (!pending_ || pending_->tables.version != data_.version) return nullptr;
    return &*pending_;
}

std::string StationService::confirmRemoval()
{
    if (!pending_) return "请先生成删除预览";
    auto error = data_.commit(pending_->tables);
    pending_.reset();
    return error;
}

} // namespace smarttransit
