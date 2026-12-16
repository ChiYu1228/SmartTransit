#include "DemoSupport.h"

using namespace smarttransit;

void showTrip(const PatternInfo& pattern)
{
    bool first = true;
    for (const auto& stop : pattern.stops) {
        if (!first) std::cout << " → ";
        first = false;
        std::cout << stop.platformName;
        if (!stop.open) std::cout << "（通过不停）";
    }
    std::cout << "，行驶 " << pattern.baseTravelSeconds << " 秒\n";
}

void stationExample(ISmartTransit& app)
{
    auto campus = checked(app.addStation("大学城"));
    auto plaza = checked(app.addStation("广场"));
    auto library = checked(app.addStation("图书馆"));
    checked(app.renameStation(plaza, "人民广场"));

    auto a = checked(app.addNode(campus, NodeKind::Platform, "大学城"));
    auto north = checked(app.addNode(plaza, NodeKind::Platform, "广场北站台"));
    auto south = checked(app.addNode(plaza, NodeKind::Platform, "广场南站台"));
    auto c = checked(app.addNode(library, NodeKind::Platform, "图书馆"));
    checked(app.addRoad({a, north, 1200, 180}));
    checked(app.addRoad({north, c, 1800, 300}));
    checked(app.addRoad({c, south, 1800, 300}));
    checked(app.addRoad({south, a, 1200, 180}));

    auto draft = checked(app.editLine());
    draft.number = "1路";
    draft.fareCents = 200;
    draft.patterns.push_back({RouteDirection::Outbound, {{a}, {north}, {c}}});
    draft = checked(app.appendReverse(draft, 0));
    draft.patterns[1].stops[1].nodeId = south;
    const auto id = checked(app.saveLine(draft)).line.id;

    std::cout << checked(app.getStation(plaza)).name << "北站台维修\n";
    checked(app.setPlatformMaintenance(north, true));
    auto line = checked(app.getLine(id));
    showTrip(line.patterns[0]);
    showTrip(line.patterns[1]);

    checked(app.setStationMaintenance(plaza, true));
    checked(app.setStationMaintenance(plaza, false));
    line = checked(app.getLine(id));
    std::cout << "整站暂停后重开，北站台" << (line.patterns[0].stops[1].open ? "开放" : "仍在维修")
              << "，南站台" << (line.patterns[1].stops[1].open ? "开放" : "停用") << '\n';

    std::cout << "北站台维修完成\n";
    checked(app.setPlatformMaintenance(north, false));
    showTrip(checked(app.getLine(id)).patterns[0]);

    auto removal = checked(app.previewRemoveStation(plaza));
    std::cout << "撤站预览涉及 " << removal.paths.size() << " 条路径，取消本次操作\n";
    checked(app.cancelRemoval(removal.ticket));

    std::cout << "仅永久取消上行的一次停靠\n";
    auto cancel = checked(app.previewCancelStop(line.patterns[0].stops[1].id));
    checked(app.confirmRemoval(cancel.ticket));
    line = checked(app.getLine(id));
    showTrip(line.patterns[0]);
    showTrip(line.patterns[1]);
}

int main()
{
    return runDemo(stationExample);
}
