#include "DemoSupport.h"
#include "../Desktop/RouteGeometry.h"

#include <cmath>
#include <iomanip>
#include <sstream>

using namespace smarttransit;

namespace {

bool interactive = false;

std::string timeText(std::int64_t time)
{
    std::ostringstream out;
    if (time >= 86400) out << "第" << time / 86400 + 1 << "天 ";
    out << std::setfill('0') << std::setw(2) << time / 3600 % 24 << ':'
        << std::setw(2) << time / 60 % 60 << ':' << std::setw(2) << time % 60;
    return out.str();
}

// 示例折线先向右、再向下、再向右。界面可按缩放比例重新计算这四个坐标。
const std::vector<desktop::DiagramPoint> layout{{0, 0}, {160, 0}, {160, 180}, {360, 180}};

void show(ISmartTransit& app, const Response<RouteProfile>& route, TripId id, std::int64_t now)
{
    auto sample = app.tripPosition(id, now);
    const auto car = checked(sample);
    auto xy = desktop::vehiclePoint(route, layout, sample);
    std::cout << timeText(now) << "  ";
    if (car.state == TripState::Cancelled) {
        std::cout << "班次取消\n";
        return;
    }
    if (!xy) throw std::runtime_error("请重新读取全线图");
    const auto i = *car.pointIndex;
    const auto& points = route.data->points;
    switch (car.state) {
    case TripState::Waiting: std::cout << "等待发车"; break;
    case TripState::AtStop: std::cout << "到达 " << points[i].name; break;
    case TripState::Passing: std::cout << "通过 " << points[i].name << "（不停）"; break;
    case TripState::Finished: std::cout << "已到终点 " << points[i].name; break;
    case TripState::InTransit:
        std::cout << points[i].name << " → " << points[i + 1].name
                  << "  " << std::lround(car.progress * 100) << '%';
        break;
    case TripState::Cancelled: break;
    }
    std::cout << "  坐标 (" << std::lround(xy->x) << ", " << std::lround(xy->y) << ')';
    if (car.nextStop) {
        std::cout << "  下一站 " << car.nextStop->stationName << ' ' << timeText(car.nextStop->time);
    }
    std::cout << '\n';
}

bool adjust(SimulationClock& clock, const std::string& input)
{
    if (input == "pause") { clock.pause(); return true; }
    if (input == "resume") { clock.resume(); return true; }
    if (input.empty()) return false;
    std::istringstream stream(input);
    int value;
    if (input[0] == '+' || input[0] == 'x') {
        stream.get();
        if (!(stream >> value) || stream.peek() != EOF) return false;
        return input[0] == '+' ? clock.advance(value) : clock.setSpeed(value);
    }
    int hour, minute, second = 0;
    char separator;
    if (!(stream >> hour >> separator >> minute) || separator != ':') return false;
    if (stream.peek() == ':') {
        stream.get();
        if (!(stream >> second)) return false;
    }
    if (stream.peek() != EOF || hour < 0 || hour > 47 || minute < 0 || minute >= 60 ||
        second < 0 || second >= 60) return false;
    return clock.seek(1, hour * 3600 + minute * 60 + second);
}

void example(ISmartTransit& app)
{
    std::vector<StationNodeId> nodes;
    for (const auto* name : {"大学城", "人民广场", "图书馆", "体育馆"}) {
        auto station = checked(app.addStation(name));
        nodes.push_back(checked(app.addNode(station, NodeKind::Platform, name)));
    }
    checked(app.addRoad({nodes[0], nodes[1], 2000, 240}));
    checked(app.addRoad({nodes[1], nodes[2], 3000, 360}));
    checked(app.addRoad({nodes[2], nodes[3], 2500, 300}));
    auto line = checked(app.editLine());
    line.number = "1路";
    line.fareCents = 200;
    line.patterns.push_back({RouteDirection::Outbound, {{nodes[0]}, {nodes[1]}, {nodes[2]}, {nodes[3]}}});
    auto pattern = checked(app.saveLine(line)).patterns[0].id;

    auto first = checked(app.addVehicle("001", 60));
    auto second = checked(app.addVehicle("002", 60));
    auto third = checked(app.addVehicle("003", 60));
    auto plan = checked(app.editServicePlan());
    plan.patternId = pattern;
    plan.weekday = 1;
    plan.periods.push_back({7 * 3600, 7 * 3600 + 1800, 600});
    plan = checked(app.saveServicePlan(plan));

    auto batch = checked(app.generateTrips(plan.id, 1));
    batch.trips.at(0).vehicleId = first;
    batch.trips.at(1).vehicleId = first;
    batch.trips.at(2).vehicleId = third;
    auto conflict = app.saveTrips(batch);
    if (conflict.ok()) throw std::runtime_error("未能识别重复占用");
    std::cout << "排班被拒绝，" << conflict.message << "，已写入 "
              << checked(app.tripsOnDay(1)).size() << " 趟\n";

    batch.trips[1].vehicleId = second;
    auto ids = checked(app.saveTrips(batch));
    checked(app.saveRunRecord({ids[0], 180, 35, false}));
    checked(app.saveRunRecord({ids[1], 0, 0, true}));
    const auto stats = checked(app.operationStats(1));
    std::cout << "周一共 " << stats.trips << " 趟，延误 " << stats.delayed << " 趟，取消 "
              << stats.cancelled << " 趟，累计上车 " << stats.boardings << " 人次\n";

    auto route = app.routeProfile(pattern);
    std::cout << "001 号车  大学城 → 人民广场 → 图书馆 → 体育馆\n";
    SimulationClock clock;
    for (int minutes : {0, 3, 7, 10, 13, 18}) {
        clock.seek(1, 7 * 3600 + minutes * 60);
        show(app, route, ids[0], clock.now());
    }

    if (!interactive) return;
    std::cout << "输入 07:10 或 07:10:30 跳转，+30 推进 30 秒，x2 倍速，pause 暂停，resume 恢复，q 退出\n";
    std::string input;
    while (std::cout << "> " && std::getline(std::cin, input) && input != "q") {
        if (adjust(clock, input)) show(app, route, ids[0], clock.now());
        else std::cout << "输入无效\n";
    }
}

} // namespace

int main(int argc, char* argv[])
{
    interactive = argc > 1 && std::string(argv[1]) == "--interactive";
    return runDemo(example);
}
