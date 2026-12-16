#include "DemoSupport.h"

using namespace smarttransit;

namespace {

constexpr int eight = 8 * 3600;

// 只为演示准备数据。每条线路在周一早上安排一趟车，minute 是距 08:00 的分钟数。
TripId schedule(ISmartTransit& app, const std::string& number, int minute,
                const std::vector<StopDraft>& stops)
{
    auto line = checked(app.editLine());
    line.number = number;
    line.patterns.push_back({RouteDirection::Outbound, stops});
    auto pattern = checked(app.saveLine(line)).patterns.at(0).id;
    auto vehicle = checked(app.addVehicle(number + "-01", 60));

    auto plan = checked(app.editServicePlan());
    plan.patternId = pattern;
    plan.weekday = 1;
    const int start = eight + minute * 60;
    plan.periods.push_back({start, start + 600, 600});
    plan = checked(app.saveServicePlan(plan));
    return checked(app.addTrip({plan.periods.at(0).id, vehicle, 1, start}));
}

void show(const Journey& route)
{
    for (std::size_t i = 0; i < route.legs.size(); ++i) {
        const auto& leg = route.legs[i];
        if (i > 0) std::cout << " → ";
        if (leg.kind == LegKind::Walk) std::cout << "步行" << leg.distanceMeters << "米";
        else std::cout << leg.name;
    }
    std::cout << "  " << route.totalSeconds / 60 << "分钟，等车" << route.waitSeconds / 60
              << "分钟，换乘" << route.transfers << "次，代价" << route.cost << '\n';
}

void example(ISmartTransit& app)
{
    auto campus = checked(app.addStation("大学城"));
    auto plaza = checked(app.addStation("人民广场"));
    auto museum = checked(app.addStation("博物馆"));
    auto library = checked(app.addStation("图书馆"));
    auto a = checked(app.addNode(campus, NodeKind::Platform, "大学城站台"));
    auto south = checked(app.addNode(plaza, NodeKind::Platform, "南站台"));
    auto north = checked(app.addNode(plaza, NodeKind::Platform, "北站台"));
    auto east = checked(app.addNode(plaza, NodeKind::Platform, "东站台"));
    auto m = checked(app.addNode(museum, NodeKind::Platform, "博物馆站台"));
    auto b = checked(app.addNode(library, NodeKind::Platform, "图书馆站台"));

    checked(app.addWalk({south, north, "南北通道", 240, 180}));
    checked(app.addWalk({south, east, "东侧通道", 400, 240}));
    auto as = checked(app.addRoad({a, south, 2000, 300}));
    auto an = checked(app.addRoad({a, north, 2300, 360}));
    auto nm = checked(app.addRoad({north, m, 1200, 180}));
    auto mb = checked(app.addRoad({m, b, 1600, 240}));
    auto eb = checked(app.addRoad({east, b, 800, 120}));
    auto ab = checked(app.addRoad({a, b, 7500, 1320}));

    schedule(app, "1路", 0, {{a, {as}}, {south}});
    auto second = schedule(app, "2路", 0, {{a, {an}}, {north}});
    schedule(app, "3路", 7, {{north, {nm}}, {m, {mb}}, {b}});
    schedule(app, "4路", 9, {{east, {eb}}, {b}});
    schedule(app, "5路", 0, {{a, {ab}}, {b}});

    std::cout << "08:00  大学城 → 图书馆\n"
              << "1路 08:05 到南站台，走到北站台需3分钟。2路 08:06 到北站台。\n"
              << "3路 08:07 从北站台发车，4路 08:09 从东站台发车。\n\n";
    JourneyQuery query{campus, library, SimulationClock::at(1, eight)};
    const auto routes = checked(app.planJourney(query));
    std::cout << "综合推荐\n";
    for (std::size_t i = 0; i < routes.size(); ++i) {
        std::cout << (i == 0 ? "首选  " : "备选  ");
        show(routes[i]);
    }

    auto firstChoice = [&](const char* title, RoutePreference preference) {
        query.preference = preference;
        auto plans = checked(app.planJourney(query));
        std::cout << title << "  ";
        if (plans.empty()) std::cout << "无可行方案\n";
        else show(plans.front());
    };
    std::cout << '\n';
    firstChoice("时间优先", RoutePreference::Fastest);
    firstChoice("少换乘  ", RoutePreference::FewerTransfers);
    firstChoice("少步行  ", RoutePreference::LessWalking);

    checked(app.setPlatformMaintenance(m, true));
    firstChoice("博物馆维修，原车通过", RoutePreference::Recommended);
    checked(app.saveRunRecord({second, 0, 0, true}));
    firstChoice("2路取消，重新查询", RoutePreference::Recommended);
}

} // namespace

int main()
{
    return runDemo(example);
}
