#include "Client.h"

namespace smarttransit::ui {
namespace {

std::string roadList(Session& s)
{
    std::ostringstream out;
    for (const auto& r : take(s.app.roads())) {
        const auto& road = r.segment;
        out << '#' << r.id.value << "  " << road.from.value << " → " << road.to.value
            << "  " << road.distanceMeters << " 米  " << road.baseTravelSeconds << " 秒  " << road.name << '\n';
    }
    return out.str();
}

void newRoad(Session& s)
{
    RoadSegment road;
    road.from = s.node("起点站台编号", true);
    road.to = s.node("终点站台编号", true);
    road.distanceMeters = s.number("路段长度（米）");
    road.baseTravelSeconds = s.number("基准行驶时间（秒）");
    road.name = s.ask("道路名称", "名称可留空");
    auto id = take(s.app.addRoad(road));
    s.report("已保存单向道路 #" + std::to_string(id.value));
}

void editRoad(Session& s)
{
    auto id = RoadSegmentId{static_cast<std::uint32_t>(s.number("选择道路编号", roadList(s)))};
    for (const auto& r : take(s.app.roads())) {
        if (r.id != id) continue;
        auto road = r.segment;
        road.name = s.ask("道路名称", "输入 - 删除未使用的路段", road.name);
        if (road.name == "-") {
            s.confirm("删除道路 #" + std::to_string(id.value));
            take(s.app.removeRoad(id));
            return s.report("道路已删除");
        }
        road.distanceMeters = s.number("路段长度（米）", "共享这条道路的所有线路会一起更新", road.distanceMeters);
        road.baseTravelSeconds = s.number("行驶时间（秒）", {}, road.baseTravelSeconds);
        s.confirm("受影响的线路数  " + std::to_string(take(s.app.linesUsingRoad(id)).size()));
        take(s.app.updateRoad(id, road));
        return s.report("道路已更新");
    }
    throw std::runtime_error("道路不存在");
}

void splitRoad(Session& s)
{
    auto id = RoadSegmentId{static_cast<std::uint32_t>(s.number("原道路编号", roadList(s)))};
    auto via = s.node("新开站台编号", true);
    int meters = s.number("原起点到新站台的距离（米）");
    int seconds = s.number("原起点到新站台的行驶时间（秒）");
    s.confirm("所有途经线路将使用拆分后的道路。总里程和时间不变，暂不增停。");
    auto result = take(s.app.splitRoad(id, via, meters, seconds));
    s.report("新道路编号  " + std::to_string(result.at(0).value) + " 和 " + std::to_string(result.at(1).value));
}

void chooseRoads(Session& s, PatternDraft& path)
{
    const bool loop = path.direction != RouteDirection::Outbound && path.direction != RouteDirection::Inbound;
    const auto count = path.stops.size();
    for (std::size_t i = 0; i + 1 < count || (loop && i < count); ++i) {
        auto& from = path.stops[i];
        auto to = path.stops[(i + 1) % count].nodeId;
        auto options = take(s.app.roadChoices(from.nodeId, to));
        if (options.paths.empty()) {
            throw std::runtime_error("请先补齐有向道路 " + std::to_string(from.nodeId.value)
                                     + " → " + std::to_string(to.value));
        }
        if (options.paths.size() == 1) {
            from.roads = options.paths.front().roads;
            continue;
        }
        std::ostringstream list;
        list << "站台 " << from.nodeId.value << " → " << to.value << '\n';
        for (std::size_t k = 0; k < options.paths.size(); ++k) {
            const auto& option = options.paths[k];
            list << k + 1 << "  " << option.distanceMeters << " 米，" << option.baseTravelSeconds << " 秒，路段";
            for (auto id : option.roads) list << "  " << id.value;
            list << '\n';
        }
        int choice = s.number("选择道路走向", list.str(), 1);
        if (choice < 1 || static_cast<std::size_t>(choice) > options.paths.size()) {
            throw std::runtime_error("走向序号无效");
        }
        from.roads = options.paths[choice - 1].roads;
    }
}

PatternDraft readPattern(Session& s, const PatternDraft& old)
{
    auto direction = s.pick("运行方向", {{1,"上行"},{2,"下行"},{3,"环线"},{4,"内环"},{5,"外环"}}, 1 + static_cast<int>(old.direction));
    if (direction < 1 || direction > 5) throw std::runtime_error("方向无效");
    PatternDraft path;
    path.id = old.id;
    path.direction = static_cast<RouteDirection>(direction - 1);
    std::ostringstream order;
    for (const auto& stop : old.stops) order << (order.tellp() > 0 ? " " : "") << stop.nodeId.value;
    auto input = s.ask("按站序输入站台编号，用空格分隔", "环线末尾不要重复首站。\n" + s.nodeList(true), order.str());
    if (input == order.str() && path.direction == old.direction && !old.stops.empty()) return old;
    std::istringstream in(input);
    int id;
    while (in >> id) {
        if (id <= 0) throw std::runtime_error("站台编号应为正整数");
        path.stops.push_back({StationNodeId{static_cast<std::uint32_t>(id)}});
    }
    if (!in.eof() || path.stops.size() < 2) throw std::runtime_error("请至少填写两个有效站台编号");
    chooseRoads(s, path);
    return path;
}

void save(Session& s, const LineDraft& draft)
{
    auto info = take(s.app.previewLine(draft));
    std::ostringstream preview;
    preview << info.line.number << "  票价 " << info.line.fareCents / 100.0 << " 元\n";
    for (const auto& path : info.patterns) {
        preview << directionText(path.direction) << "  " << path.distanceMeters << " 米，" << path.baseTravelSeconds << " 秒\n";
        for (const auto& stop : path.stops) preview << "  " << stop.stationName;
        preview << '\n';
    }
    s.confirm(preview.str());
    auto result = take(s.app.saveLine(draft));
    s.report(result.line.number + " 已保存。发车时间可在运营计划中维护。");
}

void addLine(Session& s)
{
    auto draft = take(s.app.editLine());
    draft.number = s.ask("线路路号");
    draft.fareCents = s.number("票价（分）", {}, 200);
    draft.patterns.push_back(readPattern(s, {}));
    save(s, draft);
}

void editLine(Session& s)
{
    auto draft = take(s.app.editLine(s.line()));
    draft.number = s.ask("线路路号", {}, draft.number);
    draft.fareCents = s.number("票价（分）", {}, draft.fareCents);
    std::ostringstream list;
    list << "输入 0 只改路号和票价。选择一个方向修改站序。\n";
    for (std::size_t i = 0; i < draft.patterns.size(); ++i) {
        list << i + 1 << "  " << directionText(draft.patterns[i].direction) << "  路径#" << draft.patterns[i].id.value << '\n';
    }
    list << draft.patterns.size()+1 << "  新增方向";
    auto choice = static_cast<std::size_t>(s.number("选择编辑项", list.str(), 0));
    if (choice == draft.patterns.size()+1) draft.patterns.push_back(readPattern(s, {}));
    else if (choice > 0 && choice <= draft.patterns.size()) draft.patterns[choice-1] = readPattern(s, draft.patterns[choice-1]);
    else if (choice > 0) throw std::runtime_error("编辑项不存在");
    save(s, draft);
}

void removeLine(Session& s)
{
    auto id = s.line();
    auto response = s.app.getLine(id);
    auto line = take(response);
    s.confirm("删除 " + line.line.number + " 及全部运行方向。有关联计划时系统将拒绝删除。");
    take(s.app.removeLine(id, *response.version));
    s.report("线路已删除");
}

} // namespace

Menu lineMenu()
{
    return {"道路与线路", true, {
        {"新建道路", newRoad}, {"修改或删除道路", editRoad}, {"拆分道路增设站台", splitRoad},
        {"新建线路", addLine}, {"修改线路与站序", editLine}, {"删除线路", removeLine}
    }};
}

} // namespace smarttransit::ui
