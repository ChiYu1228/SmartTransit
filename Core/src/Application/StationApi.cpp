#include "TransitApplication.h"

#include <algorithm>
#include <limits>

namespace smarttransit {

Response<StationId> TransitApplication::addStation(const std::string& name)
{
    if (!isAdmin()) return denied<StationId>();
    if (data_.nextId > std::numeric_limits<std::uint32_t>::max()) return fail<StationId>("编号已用尽");
    StationId id{static_cast<std::uint32_t>(data_.nextId)};
    auto error = stations_.addStation(id, name);
    if (!error.empty()) return fail<StationId>(error);
    return ok(id);
}

Response<StationInfo> TransitApplication::getStation(StationId id) const
{
    const auto station = stations_.findStation(id);
    if (!station) return fail<StationInfo>("站点不存在", StatusCode::NotFound);
    return ok(StationInfo{id, station->name, station->underMaintenance});
}

Response<std::vector<StationInfo>> TransitApplication::searchStations(const std::string& keyword) const
{
    std::vector<StationInfo> result;
    for (auto id : stations_.searchStations(keyword)) {
        const auto& station = *data_.stations.find(id);
        result.push_back({id, station.name, station.underMaintenance});
    }
    return ok(std::move(result));
}

Response<bool> TransitApplication::renameStation(StationId id, const std::string& name)
{
    if (!isAdmin()) return denied<bool>();
    if (!data_.stations.contains(id)) return fail<bool>("站点不存在", StatusCode::NotFound);
    return done(stations_.renameStation(id, name));
}

Response<bool> TransitApplication::setStationMaintenance(StationId id, bool closed)
{
    if (!isAdmin()) return denied<bool>();
    if (!data_.stations.contains(id)) return fail<bool>("站点不存在", StatusCode::NotFound);
    return done(stations_.setStationMaintenance(id, closed));
}

Response<StationNodeId> TransitApplication::addNode(StationId station, NodeKind kind, const std::string& name)
{
    if (!isAdmin()) return denied<StationNodeId>();
    if (!data_.stations.contains(station)) return fail<StationNodeId>("站点不存在", StatusCode::NotFound);
    if (kind == NodeKind::RoadPoint) return fail<StationNodeId>("不能手工创建撤站途经点");
    auto draft = data_;
    StationNodeId id{draft.allocateId()};
    draft.stationNodes.insert(id, {station, kind, name});
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<StationNodeId>(error);
    return ok(id);
}

Response<std::vector<NodeInfo>> TransitApplication::nodesAt(StationId station) const
{
    if (!data_.stations.contains(station)) return fail<std::vector<NodeInfo>>("站点不存在", StatusCode::NotFound);
    std::vector<NodeInfo> result;
    auto keys = data_.stationNodes.keys();
    std::sort(keys.begin(), keys.end());
    for (auto id : keys) {
        const auto& node = *data_.stationNodes.find(id);
        if (node.stationId == station) {
            result.push_back({id, station, node.kind, node.name, node.underMaintenance, stations_.isNodeOpen(id)});
        }
    }
    return ok(std::move(result));
}

Response<bool> TransitApplication::renameNode(StationNodeId id, const std::string& name)
{
    if (!isAdmin()) return denied<bool>();
    const auto* original = data_.stationNodes.find(id);
    if (!original || original->kind == NodeKind::RoadPoint) return fail<bool>("站内节点不存在", StatusCode::NotFound);
    auto draft = data_;
    auto node = *original;
    node.name = name;
    draft.stationNodes.update(id, node);
    return done(data_.commit(draft));
}

Response<bool> TransitApplication::removeNode(StationNodeId id)
{
    if (!isAdmin()) return denied<bool>();
    if (!data_.stationNodes.contains(id)) return fail<bool>("站内节点不存在", StatusCode::NotFound);
    auto draft = data_;
    draft.stationNodes.erase(id);
    const auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>("节点仍被引用，" + error, StatusCode::Conflict);
    return ok(true);
}

Response<bool> TransitApplication::setPlatformMaintenance(StationNodeId id, bool closed)
{
    if (!isAdmin()) return denied<bool>();
    if (!data_.stationNodes.contains(id)) return fail<bool>("站台不存在", StatusCode::NotFound);
    return done(stations_.setPlatformMaintenance(id, closed));
}

Response<WalkingEdgeId> TransitApplication::addWalk(const WalkingEdge& edge)
{
    if (!isAdmin()) return denied<WalkingEdgeId>();
    auto draft = data_;
    WalkingEdgeId id{draft.allocateId()};
    draft.walkingEdges.insert(id, edge);
    const auto error = data_.commit(draft);
    if (!error.empty()) return fail<WalkingEdgeId>(error);
    return ok(id);
}

Response<std::vector<WalkInfo>> TransitApplication::walksFrom(StationNodeId from) const
{
    if (!data_.stationNodes.contains(from)) return fail<std::vector<WalkInfo>>("节点不存在", StatusCode::NotFound);
    std::vector<WalkInfo> result;
    auto keys = data_.walkingEdges.keys();
    std::sort(keys.begin(), keys.end());
    for (auto id : keys) {
        const auto& walk = *data_.walkingEdges.find(id);
        if (walk.from == from) result.push_back({id, walk, stations_.isWalkOpen(id)});
    }
    return ok(std::move(result));
}

Response<bool> TransitApplication::updateWalk(WalkingEdgeId id, const WalkingEdge& edge)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.walkingEdges.update(id, edge)) return fail<bool>("通道不存在", StatusCode::NotFound);
    return done(data_.commit(draft));
}

Response<bool> TransitApplication::removeWalk(WalkingEdgeId id)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.walkingEdges.erase(id)) return fail<bool>("通道不存在", StatusCode::NotFound);
    return done(data_.commit(draft));
}

Response<RemovalInfo> TransitApplication::removalResult(const std::string& error)
{
    if (!error.empty()) return fail<RemovalInfo>(error);
    return ok(RemovalInfo{++ticket_, stations_.preview()->paths});
}

Response<RemovalInfo> TransitApplication::previewRemoveStation(StationId id, const EndpointChoices& ends)
{
    if (!isAdmin()) return denied<RemovalInfo>();
    return removalResult(stations_.previewRemoveStation(id, ends));
}

Response<RemovalInfo> TransitApplication::previewCancelStop(LineStopId id, const EndpointChoices& ends)
{
    if (!isAdmin()) return denied<RemovalInfo>();
    return removalResult(stations_.previewCancelStop(id, ends));
}

Response<bool> TransitApplication::confirmRemoval(std::uint64_t ticket)
{
    if (!isAdmin()) return denied<bool>();
    if (ticket != ticket_ || !stations_.preview()) return fail<bool>("删除预览已过期", StatusCode::Conflict);
    return done(stations_.confirmRemoval());
}

Response<bool> TransitApplication::cancelRemoval(std::uint64_t ticket)
{
    if (!isAdmin()) return denied<bool>();
    if (ticket != ticket_ || !stations_.preview()) return fail<bool>("删除预览已过期", StatusCode::Conflict);
    stations_.cancelRemoval();
    return ok(true);
}

} // namespace smarttransit
