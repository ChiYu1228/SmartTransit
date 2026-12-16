#pragma once

#include "Domain/TransitTables.h"

#include <optional>
#include <string>
#include <vector>

namespace smarttransit {

struct RemovalPreview {
    TransitTables tables;
    std::vector<PathChange> paths;
};

// 核心库内部使用。写操作返回空字符串表示成功，失败时原表不变。
class StationService {
public:
    explicit StationService(TransitTables& tables) : data_(tables) {}

    std::string addStation(StationId id, const std::string& name);
    std::optional<Station> findStation(StationId id) const;
    std::vector<StationId> searchStations(const std::string& keyword = {}) const;
    std::vector<LineId> linesAt(StationId id, bool openStopsOnly = false) const;
    std::string renameStation(StationId id, const std::string& name);

    std::string setStationMaintenance(StationId id, bool closed);
    std::string setPlatformMaintenance(StationNodeId id, bool closed);
    bool isNodeOpen(StationNodeId id) const;
    bool isStopOpen(LineStopId id) const;
    bool isWalkOpen(WalkingEdgeId id) const;

    // 永久撤站与取消一次停靠分开处理。先看预览，确认后才写入原表。
    std::string previewRemoveStation(StationId id, const EndpointChoices& choices = {});
    std::string previewCancelStop(LineStopId id, const EndpointChoices& choices = {});
    const RemovalPreview* preview() const;
    std::string confirmRemoval();
    void cancelRemoval() { pending_.reset(); }

private:
    TransitTables& data_;
    std::optional<RemovalPreview> pending_;

    std::string prepareRemoval(StationId station, LineStopId stop, const EndpointChoices& choices);
};

} // namespace smarttransit
