#pragma once

#include <SmartTransit/DTO/Workspace.h>
#include <SmartTransit/DTO/Journey.h>
#include <SmartTransit/DTO/Line.h>
#include <SmartTransit/DTO/Operation.h>
#include <SmartTransit/DTO/SystemInfo.h>
#include <SmartTransit/Types/Response.h>

#include <cstddef>

namespace smarttransit {

class ISmartTransit {
public:
    virtual ~ISmartTransit() = default;
    [[nodiscard]] virtual Response<SystemInfo> systemInfo() const = 0;
    virtual Response<Role> login(const std::string& account, const std::string& password) = 0;
    virtual Response<Role> logout() = 0;
    virtual Response<NetworkStats> networkStats() const = 0;

    // 导出和备份共用格式。导入和恢复整批替换，必须提供预览时读到的数据版本。
    virtual Response<bool> exportData(const std::string& file) const = 0;
    virtual Response<bool> importData(const std::string& file, std::uint64_t expectedVersion) = 0;
    virtual Response<bool> resetDemo(std::uint64_t expectedVersion) = 0;

    // 播放时保护正在行驶的班次。退出模拟时传 std::nullopt。
    virtual Response<bool> setSimulationTime(std::optional<std::int64_t> now) = 0;

    // 站点、站台和步行换乘
    virtual Response<StationId> addStation(const std::string& name) = 0;
    virtual Response<StationInfo> getStation(StationId id) const = 0;
    virtual Response<std::vector<StationInfo>> searchStations(const std::string& keyword = {}) const = 0;
    virtual Response<bool> renameStation(StationId id, const std::string& name) = 0;
    virtual Response<bool> setStationMaintenance(StationId id, bool closed) = 0;
    virtual Response<StationNodeId> addNode(StationId station, NodeKind kind, const std::string& name) = 0;
    virtual Response<std::vector<NodeInfo>> nodesAt(StationId station) const = 0;
    virtual Response<bool> renameNode(StationNodeId id, const std::string& name) = 0;
    virtual Response<bool> removeNode(StationNodeId id) = 0;
    virtual Response<bool> setPlatformMaintenance(StationNodeId id, bool closed) = 0;
    virtual Response<WalkingEdgeId> addWalk(const WalkingEdge& edge) = 0;
    virtual Response<std::vector<WalkInfo>> walksFrom(StationNodeId from) const = 0;
    virtual Response<bool> updateWalk(WalkingEdgeId id, const WalkingEdge& edge) = 0;
    virtual Response<bool> removeWalk(WalkingEdgeId id) = 0;

    // 撤站和取消一次停靠均先预览。新预览替换同一实例中的旧预览。
    virtual Response<RemovalInfo> previewRemoveStation(StationId id, const EndpointChoices& ends = {}) = 0;
    virtual Response<RemovalInfo> previewCancelStop(LineStopId id, const EndpointChoices& ends = {}) = 0;
    virtual Response<bool> confirmRemoval(std::uint64_t ticket) = 0;
    virtual Response<bool> cancelRemoval(std::uint64_t ticket) = 0;

    // 物理道路只在此维护。相关线路共享同一份距离和基准时间。
    virtual Response<RoadSegmentId> addRoad(const RoadSegment& segment) = 0;
    virtual Response<std::vector<RoadInfo>> roads() const = 0;
    virtual Response<bool> updateRoad(RoadSegmentId id, const RoadSegment& segment) = 0;
    // 在原路上开设新站台，两个偏移量均从路段起点算起，返回按行驶顺序排列的新路段。
    virtual Response<RoadPath> splitRoad(RoadSegmentId id, StationNodeId via,
                                         int metersToVia, int secondsToVia) = 0;
    virtual Response<bool> removeRoad(RoadSegmentId id) = 0;
    virtual Response<RoadChoices> roadChoices(StationNodeId from, StationNodeId to) const = 0;
    virtual Response<std::vector<LineSummary>> linesUsingRoad(RoadSegmentId id) const = 0;

    // 线路草稿由调用方持有。省略线路编号时创建空草稿。
    virtual Response<LineDraft> editLine(LineId id = {}) const = 0;
    // 编辑操作只返回新草稿，下标从 0 开始。保留上一次草稿即可撤销。
    virtual Response<LineDraft> insertStop(LineDraft draft, std::size_t path, std::size_t pos, StationNodeId node) const = 0;
    virtual Response<LineDraft> eraseStop(LineDraft draft, std::size_t path, std::size_t pos) const = 0;
    virtual Response<LineDraft> moveStop(LineDraft draft, std::size_t path, std::size_t from, std::size_t to) const = 0;
    virtual Response<LineDraft> appendReverse(LineDraft draft, std::size_t path) const = 0;
    virtual Response<LineInfo> previewLine(const LineDraft& draft) const = 0;
    virtual Response<LineInfo> saveLine(const LineDraft& draft) = 0;
    virtual Response<LineInfo> getLine(LineId id) const = 0;
    virtual Response<std::vector<LineSummary>> searchLines(const std::string& keyword = {}) const = 0;
    virtual Response<std::vector<LineSummary>> linesAt(StationId id, bool openStopsOnly = false) const = 0;
    virtual Response<bool> removeLine(LineId id, std::uint64_t expectedVersion) = 0;

    // 车辆
    virtual Response<VehicleId> addVehicle(const std::string& fleetNumber, int capacity) = 0;
    virtual Response<VehicleInfo> getVehicle(VehicleId id) const = 0;
    virtual Response<std::vector<VehicleInfo>> searchVehicles(const std::string& keyword = {}) const = 0;
    virtual Response<bool> updateVehicle(VehicleId id, const std::string& fleetNumber, int capacity) = 0;
    virtual Response<bool> removeVehicle(VehicleId id) = 0;

    // 运营计划与发车时段整体保存。空编号表示创建草稿。
    virtual Response<ServicePlanDraft> editServicePlan(ServicePlanId id = {}) const = 0;
    virtual Response<ServicePlanDraft> saveServicePlan(const ServicePlanDraft& draft) = 0;
    virtual Response<std::vector<ServicePlanDraft>> servicePlans(RoutePatternId pattern = {}) const = 0;
    virtual Response<bool> removeServicePlan(ServicePlanId id, std::uint64_t expectedVersion) = 0;

    // 生成未排班的发车点。分配车辆后整批保存，也可以单独调整一趟车。
    virtual Response<TripBatch> generateTrips(ServicePlanId plan, int serviceDay) const = 0;
    virtual Response<std::vector<TripId>> saveTrips(const TripBatch& batch) = 0;
    virtual Response<TripId> addTrip(const Trip& trip) = 0;
    virtual Response<TripInfo> getTrip(TripId id) const = 0;
    virtual Response<std::vector<TripInfo>> tripsOnDay(int serviceDay, RoutePatternId pattern = {}) const = 0;
    virtual Response<bool> updateTrip(TripId id, const Trip& trip) = 0;
    virtual Response<bool> removeTrip(TripId id) = 0;

    // 一个班次至多一份运行记录。再次保存时更新原记录。
    virtual Response<RunRecordId> saveRunRecord(const RunRecord& record) = 0;
    virtual Response<RunRecordInfo> getRunRecord(RunRecordId id) const = 0;
    virtual Response<bool> removeRunRecord(RunRecordId id) = 0;
    virtual Response<std::vector<RunRecordInfo>> runRecords(int day, LineId line = {},
                                                           RecordOrder order = RecordOrder::Departure) const = 0;
    virtual Response<OperationStats> operationStats(int day, LineId line = {}) const = 0;

    // 全线静态数据与瞬时位置分离，时间从模拟第 1 天零点起算。
    virtual Response<RouteProfile> routeProfile(RoutePatternId id) const = 0;
    virtual Response<TripPosition> tripPosition(TripId id, std::int64_t nowSeconds) const = 0;

    // 按乘客偏好排序，首项为推荐方案。查询成功但没有可行方案时返回空表。
    virtual Response<std::vector<Journey>> planJourney(const JourneyQuery& query) const = 0;
};

} // namespace smarttransit
