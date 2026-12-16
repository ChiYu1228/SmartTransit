#include "Snapshot.h"
#include "Domain/TransitTables.h"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>

namespace smarttransit {
namespace {

// FNV-1a 用于发现截断或意外损坏。主键、外键和运营规则仍需逐项检查。
std::uint32_t checksum(const std::string& body)
{
    std::uint32_t value = 2166136261u;
    for (unsigned char c : body) value = (value ^ c) * 16777619u;
    return value;
}

template <typename Table>
auto keys(const Table& table)
{
    auto ids = table.keys();
    std::sort(ids.begin(), ids.end());
    return ids;
}

} // namespace

std::string writeSnapshot(const TransitTables& t)
{
    std::ostringstream out;
    out << "SMARTTRANSIT 1 " << t.nextId << '\n';
    for (auto id : keys(t.stations)) {
        const auto& r = *t.stations.find(id);
        out << "station " << id.value << ' ' << r.underMaintenance << ' ' << std::quoted(r.name) << '\n';
    }
    for (auto id : keys(t.stationNodes)) {
        const auto& r = *t.stationNodes.find(id);
        out << "node " << id.value << ' ' << r.stationId.value << ' ' << static_cast<int>(r.kind)
            << ' ' << r.underMaintenance << ' ' << std::quoted(r.name) << '\n';
    }
    for (auto id : keys(t.walkingEdges)) {
        const auto& r = *t.walkingEdges.find(id);
        out << "walk " << id.value << ' ' << r.from.value << ' ' << r.to.value << ' '
            << r.distanceMeters << ' ' << r.walkSeconds << ' ' << std::quoted(r.name) << '\n';
    }
    for (auto id : keys(t.roadSegments)) {
        const auto& r = *t.roadSegments.find(id);
        out << "road " << id.value << ' ' << r.from.value << ' ' << r.to.value << ' '
            << r.distanceMeters << ' ' << r.baseTravelSeconds << ' ' << std::quoted(r.name) << '\n';
    }
    for (auto id : keys(t.lines)) {
        const auto& r = *t.lines.find(id);
        out << "line " << id.value << ' ' << r.fareCents << ' ' << std::quoted(r.number) << '\n';
    }
    for (auto id : keys(t.patterns)) {
        const auto& r = *t.patterns.find(id);
        out << "pattern " << id.value << ' ' << r.lineId.value << ' ' << static_cast<int>(r.direction) << '\n';
    }
    for (auto id : keys(t.lineStops)) {
        const auto& r = *t.lineStops.find(id);
        out << "stop " << id.value << ' ' << r.patternId.value << ' ' << r.nodeId.value << ' ' << r.sequence << '\n';
    }
    for (auto id : keys(t.routeEdges)) {
        const auto& r = *t.routeEdges.find(id);
        out << "edge " << id.value << ' ' << r.to.value << ' ' << r.roads.size();
        for (auto road : r.roads) out << ' ' << road.value;
        out << '\n';
    }
    for (auto id : keys(t.servicePlans)) {
        const auto& r = *t.servicePlans.find(id);
        out << "plan " << id.value << ' ' << r.patternId.value << ' ' << r.weekday << '\n';
    }
    for (auto id : keys(t.servicePeriods)) {
        const auto& r = *t.servicePeriods.find(id);
        out << "period " << id.value << ' ' << r.planId.value << ' ' << r.startSeconds << ' '
            << r.endSeconds << ' ' << r.headwaySeconds << '\n';
    }
    for (auto id : keys(t.vehicles)) {
        const auto& r = *t.vehicles.find(id);
        out << "vehicle " << id.value << ' ' << r.capacity << ' ' << std::quoted(r.fleetNumber) << '\n';
    }
    for (auto id : keys(t.trips)) {
        const auto& r = *t.trips.find(id);
        out << "trip " << id.value << ' ' << r.periodId.value << ' ' << r.vehicleId.value << ' '
            << r.serviceDay << ' ' << r.departureSeconds << '\n';
    }
    for (auto id : keys(t.runRecords)) {
        const auto& r = *t.runRecords.find(id);
        out << "record " << id.value << ' ' << r.tripId.value << ' ' << r.delaySeconds << ' '
            << r.boardings << ' ' << r.cancelled << '\n';
    }
    const auto body = out.str();
    return body + "CHECK " + std::to_string(checksum(body)) + "\n";
}

namespace {

// 先读有符号整数，避免把负数直接读成很大的无符号编号。
std::uint32_t readId(std::istream& in)
{
    std::int64_t n = 0;
    if (!(in >> n) || n < 0 || n > (std::numeric_limits<std::uint32_t>::max)()) {
        in.setstate(std::ios::failbit);
        return 0;
    }
    return static_cast<std::uint32_t>(n);
}

bool readRow(std::istream& in, const std::string& kind, std::uint32_t id, TransitTables& t)
{
    if (kind == "station") {
        Station row;
        in >> row.underMaintenance >> std::quoted(row.name);
        return in && t.stations.insert(StationId{id}, row);
    }
    if (kind == "node") {
        StationNode row;
        int type = 0;
        row.stationId = StationId{readId(in)};
        in >> type >> row.underMaintenance >> std::quoted(row.name);
        row.kind = static_cast<NodeKind>(type);
        return in && t.stationNodes.insert(StationNodeId{id}, row);
    }
    if (kind == "walk") {
        WalkingEdge row;
        row.from = StationNodeId{readId(in)};
        row.to = StationNodeId{readId(in)};
        in >> row.distanceMeters >> row.walkSeconds >> std::quoted(row.name);
        return in && t.walkingEdges.insert(WalkingEdgeId{id}, row);
    }
    if (kind == "road") {
        RoadSegment row;
        row.from = StationNodeId{readId(in)};
        row.to = StationNodeId{readId(in)};
        in >> row.distanceMeters >> row.baseTravelSeconds >> std::quoted(row.name);
        return in && t.roadSegments.insert(RoadSegmentId{id}, row);
    }
    if (kind == "line") {
        BusLine row;
        in >> row.fareCents >> std::quoted(row.number);
        return in && t.lines.insert(LineId{id}, row);
    }
    if (kind == "pattern") {
        RoutePattern row;
        int direction = 0;
        row.lineId = LineId{readId(in)};
        in >> direction;
        row.direction = static_cast<RouteDirection>(direction);
        return in && t.patterns.insert(RoutePatternId{id}, row);
    }
    if (kind == "stop") {
        LineStop row;
        row.patternId = RoutePatternId{readId(in)};
        row.nodeId = StationNodeId{readId(in)};
        in >> row.sequence;
        return in && t.lineStops.insert(LineStopId{id}, row);
    }
    if (kind == "edge") {
        RouteEdge row;
        row.to = LineStopId{readId(in)};
        int count = 0;
        if (!(in >> count) || count <= 0) return false;
        for (int i = 0; i < count; ++i) {
            auto road = RoadSegmentId{readId(in)};
            if (!in || !road.isValid()) return false;
            row.roads.push_back(road);
        }
        return t.routeEdges.insert(LineStopId{id}, row);
    }
    if (kind == "plan") {
        ServicePlan row;
        row.patternId = RoutePatternId{readId(in)};
        in >> row.weekday;
        return in && t.servicePlans.insert(ServicePlanId{id}, row);
    }
    if (kind == "period") {
        ServicePeriod row;
        row.planId = ServicePlanId{readId(in)};
        in >> row.startSeconds >> row.endSeconds >> row.headwaySeconds;
        return in && t.servicePeriods.insert(ServicePeriodId{id}, row);
    }
    if (kind == "vehicle") {
        Vehicle row;
        in >> row.capacity >> std::quoted(row.fleetNumber);
        return in && t.vehicles.insert(VehicleId{id}, row);
    }
    if (kind == "trip") {
        Trip row;
        row.periodId = ServicePeriodId{readId(in)};
        row.vehicleId = VehicleId{readId(in)};
        in >> row.serviceDay >> row.departureSeconds;
        return in && t.trips.insert(TripId{id}, row);
    }
    if (kind == "record") {
        RunRecord row;
        row.tripId = TripId{readId(in)};
        in >> row.delaySeconds >> row.boardings >> row.cancelled;
        return in && t.runRecords.insert(RunRecordId{id}, row);
    }
    return false;
}

} // namespace

std::string readSnapshot(const std::string& text, TransitTables& draft)
{
    if (text.size() > maxSnapshotBytes || text.find('\0') != std::string::npos) return "存档大小或内容无效";
    auto mark = text.rfind("\nCHECK ");
    if (mark == std::string::npos) return "缺少存档校验值";
    const auto body = text.substr(0, mark + 1);
    if (text.substr(mark + 1) != "CHECK " + std::to_string(checksum(body)) + "\n") {
        return "存档校验失败，文件可能已损坏";
    }

    std::istringstream in(body);
    std::string header;
    int format = 0;
    std::int64_t next = 0;
    if (!(in >> header >> format >> next) || header != "SMARTTRANSIT" || format != 1 ||
        next < 1 || next > 4294967296LL) return "存档格式或编号进度无效";
    draft.nextId = static_cast<std::uint64_t>(next);
    std::string kind;
    while (in >> kind) {
        const auto id = readId(in);
        if (!id || !readRow(in, kind, id, draft)) {
            return "未知记录、字段错误或主键重复，类型 " + kind.substr(0, 32) + " #" + std::to_string(id);
        }
        draft.nextId = std::max(draft.nextId, static_cast<std::uint64_t>(id) + 1);
    }
    // 不从文件恢复进程内版本。外键、时段和车辆占用统一交给 commit 检查。
    return {};
}

} // namespace smarttransit
