#include "DemoSupport.h"

using namespace smarttransit;

void show(const LineInfo& info)
{
    const auto& path = info.patterns.front();
    std::cout << info.line.number << "  ";
    for (std::size_t i = 0; i < path.stops.size(); ++i) {
        if (i != 0) std::cout << " → ";
        std::cout << path.stops[i].stationName;
    }
    std::cout << "，" << path.distanceMeters << " 米，" << path.baseTravelSeconds << " 秒\n";
}

void lineExample(ISmartTransit& app)
{
    auto campus = checked(app.addStation("大学城"));
    auto plaza = checked(app.addStation("人民广场"));
    auto library = checked(app.addStation("图书馆"));
    auto a = checked(app.addNode(campus, NodeKind::Platform, "东站台"));
    auto b = checked(app.addNode(plaza, NodeKind::Platform, "北站台"));
    auto c = checked(app.addNode(library, NodeKind::Platform, "西站台"));

    // 两条线路只需登记同一批道路一次。
    auto ab = checked(app.addRoad({a, b, 2000, 240, "大学路"}));
    auto bc = checked(app.addRoad({b, c, 3000, 360, "图书馆路"}));
    auto local = checked(app.editLine());
    local.number = "1路";
    local.fareCents = 200;
    local.patterns.push_back({RouteDirection::Outbound, {{a}, {b}, {c}}});
    const auto localId = checked(app.saveLine(local)).line.id;

    auto express = checked(app.editLine());
    express.number = "快2路";
    express.fareCents = 300;
    express.patterns.push_back({RouteDirection::Outbound, {{a}, {c}}});
    const auto expressId = checked(app.saveLine(express)).line.id;
    show(checked(app.getLine(localId)));
    show(checked(app.getLine(expressId)));
    std::cout << "人民广场停靠线路 " << checked(app.linesAt(plaza)).size()
              << " 条，使用图书馆路的线路 " << checked(app.linesUsingRoad(bc)).size() << " 条\n";

    std::cout << "只更新一次图书馆路的行驶时间\n";
    checked(app.updateRoad(bc, {b, c, 3000, 420, "图书馆路"}));
    show(checked(app.getLine(localId)));
    show(checked(app.getLine(expressId)));

    // 增建直达道路后，旧线路仍沿原路运行。新线路需要明确选择走向。
    checked(app.addRoad({a, c, 4500, 480, "直达路"}));
    auto extra = checked(app.editLine());
    extra.number = "3路";
    extra.fareCents = 200;
    extra.patterns.push_back({RouteDirection::Outbound, {{a}, {c}}});
    auto result = app.previewLine(extra);
    if (result.code == StatusCode::AmbiguousRoadPath) {
        auto choices = checked(app.roadChoices(a, c));
        std::cout << "3路有 " << choices.paths.size() << " 种走向可选，本次选大学路和图书馆路\n";
        extra.patterns[0].stops[0].roads = {ab, bc};
    }
    show(checked(app.saveLine(extra)));

    std::cout << "快2路增停人民广场，先预览再保存\n";
    auto old = checked(app.editLine(expressId));
    auto changed = checked(app.insertStop(old, 0, 1, b));
    show(checked(app.previewLine(changed)));
    std::cout << "保存前该站停靠线路 " << checked(app.linesAt(plaza)).size() << " 条\n";
    checked(app.saveLine(changed));
    std::cout << "保存后该站停靠线路 " << checked(app.linesAt(plaza)).size() << " 条\n";

    // 新开一站，原有三条线路都经过这个位置，只有 1 路新增停靠。
    auto museum = checked(app.addStation("博物馆"));
    auto m = checked(app.addNode(museum, NodeKind::Platform, "南站台"));
    auto pair = checked(app.splitRoad(bc, m, 1000, 140));
    std::cout << "新开博物馆站，更新道路后有 " << checked(app.linesUsingRoad(pair[0])).size()
              << " 条线路经过，停靠 " << checked(app.linesAt(museum)).size() << " 条\n";
    auto adjusted = checked(app.insertStop(checked(app.editLine(localId)), 0, 2, m));
    show(checked(app.saveLine(adjusted)));
    show(checked(app.getLine(expressId)));
}

int main()
{
    return runDemo(lineExample);
}
