#include "Domain/TransitTables.h"
#include "Ports/TransitStore.h"

#include "DataStructure/SeqList.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace smarttransit {
namespace {

std::string problem(const char* table, std::uint32_t id, const char* message)
{
    return std::string(table) + " #" + std::to_string(id) + " " + message;
}

bool blank(const std::string& text)
{
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

std::string checkStations(const TransitTables& t)
{
    for (auto id : t.stations.keys()) {
        if (!id.isValid() || blank(t.stations.find(id)->name)) {
            return problem("站点", id.value, "编号或名称无效");
        }
    }
    for (auto id : t.stationNodes.keys()) {
        const auto& node = *t.stationNodes.find(id);
        if (node.kind == NodeKind::RoadPoint) {
            if (!id.isValid() || node.stationId.isValid() || !t.touchesRoad(id)) {
                return problem("道路途经点", id.value, "必须脱离客运站点且仍有路段引用");
            }
            continue;
        }
        if (node.kind != NodeKind::Platform && node.kind != NodeKind::EntranceExit &&
            node.kind != NodeKind::Junction) return problem("站内节点", id.value, "类型无效");
        if (!id.isValid() || blank(node.name) || !t.stations.contains(node.stationId)) {
            return problem("站内节点", id.value, "编号、名称或所属站点无效");
        }
    }
    for (auto id : t.walkingEdges.keys()) {
        const auto& edge = *t.walkingEdges.find(id);
        if (!id.isValid() || !t.stationNodes.contains(edge.from) ||
            !t.stationNodes.contains(edge.to) || edge.from == edge.to) {
            return problem("步行通道", id.value, "编号或端点无效");
        }
        if (t.stationNodes.find(edge.from)->kind == NodeKind::RoadPoint ||
            t.stationNodes.find(edge.to)->kind == NodeKind::RoadPoint) {
            return problem("步行通道", id.value, "不能连接已撤站的道路途经点");
        }
        if (edge.distanceMeters < 0 || edge.walkSeconds <= 0) {
            return problem("步行通道", id.value, "距离不能为负，步行时间必须为正");
        }
    }
    return {};
}

bool roadEndpoint(const StationNode* node)
{
    return node && (node->kind == NodeKind::Platform || node->kind == NodeKind::RoadPoint);
}

std::string checkRoads(const TransitTables& t)
{
    for (auto id : t.roadSegments.keys()) {
        const auto& road = *t.roadSegments.find(id);
        if (!id.isValid() || road.from == road.to ||
            !roadEndpoint(t.stationNodes.find(road.from)) || !roadEndpoint(t.stationNodes.find(road.to))) {
            return problem("道路", id.value, "必须连接两个不同的站台或道路途经点");
        }
        if (road.distanceMeters <= 0 || road.baseTravelSeconds <= 0) {
            return problem("道路", id.value, "距离和基准行驶时间必须为正");
        }
    }
    return {};
}

std::string checkLines(const TransitTables& t, OperationIndex& index)
{
    std::set<std::string> numbers;
    for (auto id : t.lines.keys()) {
        const auto& line = *t.lines.find(id);
        if (!id.isValid() || blank(line.number) || line.fareCents < 0) {
            return problem("线路", id.value, "编号、路号或票价无效");
        }
        if (!numbers.insert(line.number).second) {
            return problem("线路", id.value, "路号重复");
        }
    }

    // 只在检查期间按路径归组。站序以 lineStops 中的 sequence 为准。
    std::map<RoutePatternId, SeqList<LineStopId>> groups;
    for (auto id : t.lineStops.keys()) {
        const auto& stop = *t.lineStops.find(id);
        const auto* node = t.stationNodes.find(stop.nodeId);
        if (!id.isValid() || !t.patterns.contains(stop.patternId)) {
            return problem("停靠记录", id.value, "编号或所属路径无效");
        }
        if (!node || node->kind != NodeKind::Platform) {
            return problem("停靠记录", id.value, "必须引用已有站台");
        }
        groups[stop.patternId].pushBack(id);
    }
    for (auto from : t.routeEdges.keys()) {
        const auto& edge = *t.routeEdges.find(from);
        if (!t.lineStops.contains(from) || !t.lineStops.contains(edge.to)) {
            return problem("行驶区间", from.value, "引用了不存在的停靠记录");
        }
        auto node = t.lineStops.find(from)->nodeId;
        for (auto id : edge.roads) {
            const auto* road = t.roadSegments.find(id);
            if (!road || road->from != node) {
                return problem("行驶区间", from.value, "路段不存在、方向错误或未按顺序连接");
            }
            node = road->to;
        }
        if (edge.roads.empty() || node != t.lineStops.find(edge.to)->nodeId) {
            return problem("行驶区间", from.value, "道路未到达下一站台");
        }
    }

    std::set<LineId> routed;
    for (auto id : t.patterns.keys()) {
        const auto& pattern = *t.patterns.find(id);
        if (!pattern.isLoop() && pattern.direction != RouteDirection::Outbound &&
            pattern.direction != RouteDirection::Inbound) {
            return problem("运行路径", id.value, "方向无效");
        }
        if (!id.isValid() || !t.lines.contains(pattern.lineId)) {
            return problem("运行路径", id.value, "编号或所属线路无效");
        }
        routed.insert(pattern.lineId);
        auto& order = groups[id];
        if (order.size() < 2) {
            return problem("运行路径", id.value, "至少需要两次停靠");
        }
        std::sort(order.begin(), order.end(), [&t](LineStopId a, LineStopId b) {
            return t.lineStops.find(a)->sequence < t.lineStops.find(b)->sequence;
        });

        for (std::size_t i = 0; i < order.size(); ++i) {
            const auto from = order[i];
            if (t.lineStops.find(from)->sequence != static_cast<int>(i + 1)) {
                return problem("运行路径", id.value, "站序必须从 1 开始且连续、不重复");
            }

            // 普通路径的末站没有后继，环线末站的后继是首站。
            const auto* edge = t.routeEdges.find(from);
            if (i + 1 == order.size() && !pattern.isLoop()) {
                if (edge) {
                    return problem("行驶区间", from.value, "普通路径的末站不能有后继");
                }
            } else if (!edge || edge->to != order[(i + 1) % order.size()]) {
                return problem("行驶区间", from.value, "缺少区间或终点与站序不符");
            }
        }
        index.addPattern(t, id, order);
    }
    if (routed.size() != t.lines.size()) return "每条线路必须至少有一条运行路径";
    return {};
}

std::string checkSchedules(const TransitTables& t)
{
    std::set<std::pair<RoutePatternId, int>> planKeys;
    for (auto id : t.servicePlans.keys()) {
        const auto& plan = *t.servicePlans.find(id);
        if (!id.isValid() || !t.patterns.contains(plan.patternId) ||
            plan.weekday < 1 || plan.weekday > 7) {
            return problem("运营计划", id.value, "编号、运行路径或星期无效");
        }
        if (!planKeys.emplace(plan.patternId, plan.weekday).second) {
            return problem("运营计划", id.value, "同一路径和星期已有计划");
        }
    }

    std::map<ServicePlanId, std::vector<ServicePeriod>> byPlan;
    for (auto id : t.servicePeriods.keys()) {
        const auto& period = *t.servicePeriods.find(id);
        if (!id.isValid() || !t.servicePlans.contains(period.planId)) {
            return problem("发车时段", id.value, "编号或所属计划无效");
        }
        if (period.startSeconds < 0 || period.endSeconds <= period.startSeconds ||
            period.headwaySeconds <= 0) {
            return problem("发车时段", id.value, "起止时间或发车间隔无效");
        }
        auto& periods = byPlan[period.planId];
        for (const auto& other : periods) {
            if (period.startSeconds < other.endSeconds && other.startSeconds < period.endSeconds) {
                return problem("发车时段", id.value, "与同一计划下的其他时段重叠");
            }
        }
        periods.push_back(period);
    }
    if (byPlan.size() != t.servicePlans.size()) return "每份运营计划必须至少有一个发车时段";
    return {};
}

std::string checkOperations(const TransitTables& t)
{
    std::set<std::string> fleetNumbers;
    for (auto id : t.vehicles.keys()) {
        const auto& vehicle = *t.vehicles.find(id);
        if (!id.isValid() || blank(vehicle.fleetNumber) || vehicle.capacity <= 0) {
            return problem("车辆", id.value, "编号、车辆自编号或载客量无效");
        }
        if (!fleetNumbers.insert(vehicle.fleetNumber).second) {
            return problem("车辆", id.value, "车辆自编号重复");
        }
    }
    for (auto id : t.trips.keys()) {
        const auto& trip = *t.trips.find(id);
        const auto* period = t.servicePeriods.find(trip.periodId);
        if (!id.isValid() || !period || !t.vehicles.contains(trip.vehicleId)) {
            return problem("班次", id.value, "编号、发车时段或车辆无效");
        }
        const auto& plan = *t.servicePlans.find(period->planId);
        if (trip.serviceDay < 1 || (trip.serviceDay - 1) % 7 + 1 != plan.weekday) {
            return problem("班次", id.value, "运营日与计划星期不符");
        }
        if (trip.departureSeconds < period->startSeconds ||
            trip.departureSeconds >= period->endSeconds ||
            (trip.departureSeconds - period->startSeconds) % period->headwaySeconds != 0) {
            return problem("班次", id.value, "发车时间不符合时段或间隔");
        }
    }
    std::set<TripId> recorded;
    for (auto id : t.runRecords.keys()) {
        const auto& row = *t.runRecords.find(id);
        if (!id.isValid() || !t.trips.contains(row.tripId) || !recorded.insert(row.tripId).second) {
            return problem("运行记录", id.value, "编号无效、班次不存在或重复登记");
        }
        if (row.boardings < 0 || (row.cancelled && row.boardings != 0)) {
            return problem("运行记录", id.value, "客流量无效或已取消的班次仍有乘客");
        }
    }
    return {};
}

std::string validateAndIndex(const TransitTables& data, OperationIndex& index)
{
    // 先校验引用关系。只在对应的数据完整时构建时间轴和排班索引。
    std::string error = checkStations(data);
    if (!error.empty()) return error;
    error = checkRoads(data);
    if (!error.empty()) return error;
    error = checkLines(data, index);
    if (!error.empty()) return error;
    error = checkSchedules(data);
    if (!error.empty()) return error;
    error = checkOperations(data);
    if (!error.empty()) return error;
    return index.addTrips(data);
}

// 开启模拟时，已经发出的车沿原路跑完。站台维修只影响上下客，不改变行驶轨迹。
bool sameRoute(const TripTimeline& a, const TripTimeline& b)
{
    if (a.points.size() != b.points.size()) return false;
    for (std::size_t i = 0; i < a.points.size(); ++i) {
        const auto& x = a.points[i].point;
        const auto& y = b.points[i].point;
        if (x.nodeId != y.nodeId || x.stopId != y.stopId || x.roadId != y.roadId ||
            x.offsetSeconds != y.offsetSeconds || x.distanceMeters != y.distanceMeters) return false;
    }
    return true;
}

std::string checkMovingTrips(const TransitTables& data, const OperationIndex& next)
{
    if (!data.simulationTime) return {};
    const auto now = *data.simulationTime;
    const auto& old = data.operations;
    for (auto id : old.departures.keys()) {
        const auto& trip = *old.departures.find(id);
        if (!trip.departure || now < *trip.departure || now >= *trip.arrival) continue;
        auto after = next.departures.find(id);
        if (!after || trip.patternId != after->patternId || trip.trip.vehicleId != after->trip.vehicleId ||
            trip.departure != after->departure ||
            !sameRoute(*old.timelines.find(trip.patternId), *next.timelines.find(trip.patternId))) {
            return problem("班次", id.value, "正在运行，请在到站后或结束模拟后调整");
        }
    }
    return {};
}

} // namespace

std::string TransitTables::validate() const
{
    OperationIndex index;
    return validateAndIndex(*this, index);
}

std::uint32_t TransitTables::allocateId()
{
    if (nextId > std::numeric_limits<std::uint32_t>::max()) return 0;
    return static_cast<std::uint32_t>(nextId++);
}

// 单线程下统一提交。校验前不触碰原表，交换容器后只递增一次版本。
std::string TransitTables::commit(TransitTables& draft)
{
    if (this == &draft || draft.version != version) return "数据已变化，请重新读取";
    OperationIndex index;
    auto error = validateAndIndex(draft, index);
    if (!error.empty()) return error;
    error = checkMovingTrips(*this, index);
    if (!error.empty()) return error;

    // 写出失败时原表和版本均不变。存储成功后只交换已分配好的容器。
    if (store) {
        error = store->save(draft);
        if (!error.empty()) return error;
    }

    stations.swap(draft.stations);
    stationNodes.swap(draft.stationNodes);
    walkingEdges.swap(draft.walkingEdges);
    roadSegments.swap(draft.roadSegments);
    lines.swap(draft.lines);
    patterns.swap(draft.patterns);
    lineStops.swap(draft.lineStops);
    routeEdges.swap(draft.routeEdges);
    servicePlans.swap(draft.servicePlans);
    servicePeriods.swap(draft.servicePeriods);
    vehicles.swap(draft.vehicles);
    trips.swap(draft.trips);
    runRecords.swap(draft.runRecords);
    operations.timelines.swap(index.timelines);
    operations.departures.swap(index.departures);
    std::swap(nextId, draft.nextId);
    ++version;
    return {};
}

// 只读取通过校验的道路序列，查询结果随共享路段变化。
RoadChoice TransitTables::describeRoads(const RoadPath& path) const
{
    RoadChoice result;
    result.roads = path;
    for (auto id : path) {
        const auto& road = *roadSegments.find(id);
        result.distanceMeters += road.distanceMeters;
        result.baseTravelSeconds += road.baseTravelSeconds;
    }
    return result;
}

bool TransitTables::isNodeOpen(StationNodeId id) const
{
    const auto* node = stationNodes.find(id);
    if (!node || node->underMaintenance) return false;
    const auto* station = stations.find(node->stationId);
    return station && !station->underMaintenance;
}

bool TransitTables::touchesRoad(StationNodeId id) const
{
    for (auto key : roadSegments.keys()) {
        const auto& road = *roadSegments.find(key);
        if (road.from == id || road.to == id) return true;
    }
    return false;
}

} // namespace smarttransit
