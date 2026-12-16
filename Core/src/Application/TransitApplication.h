#pragma once

#include <SmartTransit/Interface/ISmartTransit.h>
#include "Domain/Station/StationService.h"
#include "Ports/TransitStore.h"

#include <memory>

#include <utility>

namespace smarttransit {

class TransitApplication final : public ISmartTransit {
public:
    std::string initialize(const OpenOptions& options);
    [[nodiscard]] Response<SystemInfo> systemInfo() const override;
    Response<Role> login(const std::string& account, const std::string& password) override;
    Response<Role> logout() override;
    Response<NetworkStats> networkStats() const override;

    // 导出和备份共用格式。导入和恢复整批替换，必须提供预览时读到的数据版本。
    Response<bool> exportData(const std::string& file) const override;
    Response<bool> importData(const std::string& file, std::uint64_t expectedVersion) override;
    Response<bool> resetDemo(std::uint64_t expectedVersion) override;

    // 播放时保护正在行驶的班次。退出模拟时传 std::nullopt。
    Response<bool> setSimulationTime(std::optional<std::int64_t> now) override;

    Response<StationId> addStation(const std::string& name) override;
    Response<StationInfo> getStation(StationId id) const override;
    Response<std::vector<StationInfo>> searchStations(const std::string& keyword) const override;
    Response<bool> renameStation(StationId id, const std::string& name) override;
    Response<bool> setStationMaintenance(StationId id, bool closed) override;
    Response<StationNodeId> addNode(StationId station, NodeKind kind, const std::string& name) override;
    Response<std::vector<NodeInfo>> nodesAt(StationId station) const override;
    Response<bool> renameNode(StationNodeId id, const std::string& name) override;
    Response<bool> removeNode(StationNodeId id) override;
    Response<bool> setPlatformMaintenance(StationNodeId id, bool closed) override;
    Response<WalkingEdgeId> addWalk(const WalkingEdge& edge) override;
    Response<std::vector<WalkInfo>> walksFrom(StationNodeId from) const override;
    Response<bool> updateWalk(WalkingEdgeId id, const WalkingEdge& edge) override;
    Response<bool> removeWalk(WalkingEdgeId id) override;

    Response<RemovalInfo> previewRemoveStation(StationId id, const EndpointChoices& ends) override;
    Response<RemovalInfo> previewCancelStop(LineStopId id, const EndpointChoices& ends) override;
    Response<bool> confirmRemoval(std::uint64_t ticket) override;
    Response<bool> cancelRemoval(std::uint64_t ticket) override;

    Response<RoadSegmentId> addRoad(const RoadSegment& segment) override;
    Response<std::vector<RoadInfo>> roads() const override;
    Response<bool> updateRoad(RoadSegmentId id, const RoadSegment& segment) override;
    Response<RoadPath> splitRoad(RoadSegmentId id, StationNodeId via,
                                 int metersToVia, int secondsToVia) override;
    Response<bool> removeRoad(RoadSegmentId id) override;
    Response<RoadChoices> roadChoices(StationNodeId from, StationNodeId to) const override;
    Response<std::vector<LineSummary>> linesUsingRoad(RoadSegmentId id) const override;

    Response<LineDraft> editLine(LineId id) const override;
    Response<LineDraft> insertStop(LineDraft draft, std::size_t path, std::size_t pos, StationNodeId node) const override;
    Response<LineDraft> eraseStop(LineDraft draft, std::size_t path, std::size_t pos) const override;
    Response<LineDraft> moveStop(LineDraft draft, std::size_t path, std::size_t from, std::size_t to) const override;
    Response<LineDraft> appendReverse(LineDraft draft, std::size_t path) const override;
    Response<LineInfo> previewLine(const LineDraft& draft) const override;
    Response<LineInfo> saveLine(const LineDraft& draft) override;
    Response<LineInfo> getLine(LineId id) const override;
    Response<std::vector<LineSummary>> searchLines(const std::string& keyword) const override;
    Response<std::vector<LineSummary>> linesAt(StationId id, bool openStopsOnly) const override;
    Response<bool> removeLine(LineId id, std::uint64_t expectedVersion) override;

    Response<VehicleId> addVehicle(const std::string& fleetNumber, int capacity) override;
    Response<VehicleInfo> getVehicle(VehicleId id) const override;
    Response<std::vector<VehicleInfo>> searchVehicles(const std::string& keyword) const override;
    Response<bool> updateVehicle(VehicleId id, const std::string& fleetNumber, int capacity) override;
    Response<bool> removeVehicle(VehicleId id) override;

    Response<ServicePlanDraft> editServicePlan(ServicePlanId id) const override;
    Response<ServicePlanDraft> saveServicePlan(const ServicePlanDraft& draft) override;
    Response<std::vector<ServicePlanDraft>> servicePlans(RoutePatternId pattern) const override;
    Response<bool> removeServicePlan(ServicePlanId id, std::uint64_t expectedVersion) override;

    Response<TripBatch> generateTrips(ServicePlanId plan, int serviceDay) const override;
    Response<std::vector<TripId>> saveTrips(const TripBatch& batch) override;
    Response<TripId> addTrip(const Trip& trip) override;
    Response<TripInfo> getTrip(TripId id) const override;
    Response<std::vector<TripInfo>> tripsOnDay(int serviceDay, RoutePatternId pattern) const override;
    Response<bool> updateTrip(TripId id, const Trip& trip) override;
    Response<bool> removeTrip(TripId id) override;

    Response<RunRecordId> saveRunRecord(const RunRecord& record) override;
    Response<RunRecordInfo> getRunRecord(RunRecordId id) const override;
    Response<bool> removeRunRecord(RunRecordId id) override;
    Response<std::vector<RunRecordInfo>> runRecords(int day, LineId line,
                                                   RecordOrder order) const override;
    Response<OperationStats> operationStats(int day, LineId line) const override;

    Response<RouteProfile> routeProfile(RoutePatternId id) const override;
    Response<TripPosition> tripPosition(TripId id, std::int64_t nowSeconds) const override;
    Response<std::vector<Journey>> planJourney(const JourneyQuery& query) const override;

private:
    Role role_ = Role::Guest;
    StorageMode mode_ = StorageMode::Memory;
    std::unique_ptr<TransitStore> store_;
    TransitTables data_;
    StationService stations_{data_};
    std::uint64_t ticket_ = 0;

    template <typename T>
    Response<T> ok(T value) const
    {
        return {StatusCode::Ok, {}, std::move(value), data_.version};
    }

    template <typename T>
    Response<T> fail(const std::string& why, StatusCode code = StatusCode::InvalidArgument) const
    {
        return {code, why, std::nullopt, data_.version};
    }

    bool isAdmin() const { return role_ == Role::Administrator; }

    template <typename T>
    Response<T> denied() const
    {
        return fail<T>("此操作需要管理员登录", StatusCode::PermissionDenied);
    }

    Response<bool> done(const std::string& error) const;
    Response<RemovalInfo> removalResult(const std::string& error);
    std::vector<LineSummary> summaries(const std::vector<LineId>& ids) const;
};

} // namespace smarttransit
