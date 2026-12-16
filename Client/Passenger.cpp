#include "Client.h"

#include <cmath>
#include <iomanip>

namespace smarttransit::ui {

std::string describeJourney(const Journey& journey)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << journey.totalSeconds / 60.0 << " 分钟，"
        << "换乘 " << journey.transfers << " 次，步行 " << journey.walkMeters << " 米";
    if (journey.arrival) out << "，" << timeText(*journey.arrival) << " 到达";
    out << '\n';
    if (journey.legs.empty()) out << "已经在目的地\n";
    for (const auto& leg : journey.legs) {
        if (leg.waitSeconds) out << "  候车 " << leg.waitSeconds << " 秒\n";
        if (leg.kind == LegKind::Walk) {
            out << "  步行 " << leg.points.front().nodeName << " → " << leg.points.back().nodeName
                << "  " << leg.name << "  " << leg.distanceMeters << " 米\n";
        } else {
            out << "  乘 " << leg.name;
            if (leg.tripId.isValid()) out << "  班次#" << leg.tripId.value;
            out << "  " << leg.points.front().nodeName << " 上车\n    ";
            for (std::size_t i = 0; i < leg.points.size(); ++i) {
                if (i) out << " → ";
                out << leg.points[i].stationName << (leg.points[i].open ? "" : "（通过不停）");
            }
            out << "  " << leg.points.back().nodeName << " 下车\n";
        }
    }
    return out.str();
}

namespace {

void plan(Session& s)
{
    auto a = s.station("起点站");
    auto b = s.station("终点站");
    JourneyQuery query{a, b};
    int day = s.number("出发日", "第 1 天为周一。输入 0 按线路估算，不计算候车。", 1);
    if (day > 0) query.departure = SimulationClock::at(day, s.time("出发时刻"));
    const int choice = s.number("出行偏好", "1 综合推荐   2 时间优先   3 少换乘   4 少步行", 1);
    if (choice < 1 || choice > 4) throw std::runtime_error("请选择 1 至 4");
    query.preference = static_cast<RoutePreference>(choice - 1);
    auto plans = take(s.app.planJourney(query));
    std::ostringstream out;
    if (plans.empty()) out << "没有可行方案，请检查班次、出发时间或站台开放状态。";
    for (std::size_t i = 0; i < plans.size(); ++i) {
        out << (i ? "\n备选  " : "首选  ") << describeJourney(plans[i]);
    }
    s.report(out.str());
}

void lineLookup(Session& s)
{
    auto info = take(s.app.getLine(s.line()));
    std::ostringstream out;
    out << info.line.number << "  票价 " << info.line.fareCents / 100.0 << " 元\n";
    for (const auto& p : info.patterns) {
        out << '\n' << directionText(p.direction) << "  路径#" << p.id.value << "  "
            << p.distanceMeters << " 米  " << p.baseTravelSeconds << " 秒\n";
        for (const auto& stop : p.stops) {
            out << "  " << stop.stationName << " · " << stop.platformName
                << (stop.open ? "" : "（通过不停）") << '\n';
        }
        if (p.direction != RouteDirection::Outbound && p.direction != RouteDirection::Inbound) {
            out << "  回到 " << p.stops.front().stationName << '\n';
        }
        for (const auto& plan : take(s.app.servicePlans(p.id))) {
            for (const auto& period : plan.periods) {
                out << "  星期" << plan.weekday << "  " << timeText(period.startSeconds) << " 至 "
                    << timeText(period.endSeconds) << "（不含），间隔 " << period.headwaySeconds << " 秒\n";
            }
        }
    }
    s.report(out.str());
}

void stationLookup(Session& s)
{
    auto id = s.station();
    auto station = take(s.app.getStation(id));
    std::ostringstream out;
    out << station.name << (station.underMaintenance ? "（整站维修）" : "") << '\n';
    for (const auto& n : take(s.app.nodesAt(id))) {
        out << "  #" << n.id.value << " " << n.name << (n.open ? "" : "（停用）") << '\n';
        for (auto& walk : take(s.app.walksFrom(n.id))) {
            out << "    通道#" << walk.id.value << " " << walk.edge.name << " → 节点#" << walk.edge.to.value
                << "  " << walk.edge.walkSeconds << " 秒" << (walk.open ? "" : "（关闭）") << '\n';
        }
    }
    auto lines = take(s.app.linesAt(id));
    out << "\n计划停靠 " << lines.size() << " 条线路\n";
    for (const auto& l : lines) out << l.number << "  ";
    out << "\n当前有开放站台的线路\n";
    for (const auto& l : take(s.app.linesAt(id, true))) out << l.number << "  ";
    s.report(out.str());
}

void overview(Session& s)
{
    auto stats = take(s.app.networkStats());
    std::ostringstream out;
    out << stats.lines << " 条线路，" << stats.patterns << " 个运行方向，" << stats.stations << " 个站点，"
        << stats.platforms << " 个站台\n" << stats.vehicles << " 辆车，" << stats.trips << " 个班次，"
        << stats.records << " 份运行记录\n\n";
    for (const auto& l : take(s.app.searchLines())) {
        const auto line = take(s.app.getLine(l.id));
        for (const auto& pattern : line.patterns) {
            out << l.number << "  " << directionText(pattern.direction) << "  "
                << pattern.stops.front().stationName << " → " << pattern.stops.back().stationName
                << "  共 " << pattern.stops.size() << " 站\n";
        }
    }
    s.report(out.str());
}

void locate(Session& s)
{
    const auto trip = s.trip();
    const auto time = SimulationClock::at(trip.trip.serviceDay, s.time("模拟时刻"));
    auto car = take(s.app.tripPosition(trip.id, time));
    if (car.state == TripState::Cancelled) return s.report("该班次已取消");
    auto points = take(s.app.routeProfile(trip.patternId)).points;
    auto i = *car.pointIndex;
    std::ostringstream out;
    out << timeText(time) << "  " << points[i].name;
    switch (car.state) {
    case TripState::Waiting: out << "  等待发车"; break;
    case TripState::AtStop: out << "  到站"; break;
    case TripState::Passing: out << "  通过不停"; break;
    case TripState::InTransit:
        out << " → " << points.at(i + 1).name << "  " << std::lround(car.progress * 100) << "%";
        break;
    case TripState::Finished: out << "  已到终点"; break;
    case TripState::Cancelled: break;
    }
    if (car.nextStop) out << "\n下一站  " << car.nextStop->stationName << "  " << timeText(car.nextStop->time);
    out << "\n累计行驶 " << std::llround(car.distanceMeters) << " 米";
    s.report(out.str());
}

void records(Session& s)
{
    int day = s.number("运营日", "第 1 天为周一", 1);
    int order = s.number("记录排序", "1 发车时间   2 延误从高到低   3 上车人次从高到低", 1);
    if (order < 1 || order > 3) throw std::runtime_error("请选择 1 至 3");
    auto stats = take(s.app.operationStats(day));
    auto rows = take(s.app.runRecords(day, {}, static_cast<RecordOrder>(order - 1)));
    std::ostringstream out;
    out << "计划 " << stats.trips << " 趟，已记录 " << stats.recorded << " 趟，延误 " << stats.delayed
        << " 趟，取消 " << stats.cancelled << " 趟，上车 " << stats.boardings << " 人次\n\n";
    for (const auto& row : rows) {
        const auto& r = row.record;
        auto trip = take(s.app.getTrip(r.tripId));
        out << "记录#" << row.id.value << "  " << take(s.app.getLine(trip.lineId)).line.number
            << "  班次#" << trip.id.value << "  " << timeText(trip.trip.departureSeconds);
        if (r.cancelled) out << "  取消";
        else out << "  偏移 " << r.delaySeconds << " 秒  " << r.boardings << " 人次";
        out << '\n';
    }
    s.report(out.str());
}

} // namespace

Menu passengerMenu()
{
    return {"乘客查询", false, {
        {"出行方案", plan}, {"按线路查站点", lineLookup}, {"按站点查线路", stationLookup},
        {"线网概览", overview}, {"班次定位", locate}, {"运营统计与排序", records}
    }};
}

} // namespace smarttransit::ui
