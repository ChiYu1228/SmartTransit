#include "Client.h"

namespace smarttransit::ui {
namespace {

void addStation(Session& s)
{
    auto id = take(s.app.addStation(s.ask("站点名称")));
    s.report("已创建站点 #" + std::to_string(id.value) + "。可在“新建站台或出入口”中为它添加站台。");
}

void renameStation(Session& s)
{
    auto id = s.station();
    auto name = s.ask("新站名", {}, take(s.app.getStation(id)).name);
    take(s.app.renameStation(id, name));
    s.report("站名已更新");
}

void addNode(Session& s)
{
    auto station = s.station();
    int type = s.pick("节点类型", {{1,"站台"},{2,"出入口"},{3,"站内连接点"}}, 1);
    if (type < 1 || type > 3) throw std::runtime_error("请选择 1 至 3");
    auto id = take(s.app.addNode(station, static_cast<NodeKind>(type - 1), s.ask("节点名称")));
    s.report("节点编号 #" + std::to_string(id.value));
}

void editNode(Session& s)
{
    auto id = s.node("选择节点");
    auto text = s.ask("新名称", "输入 - 删除尚未被引用的节点");
    if (text == "-") {
        s.confirm("删除节点 #" + std::to_string(id.value));
        take(s.app.removeNode(id));
    } else take(s.app.renameNode(id, text));
    s.report("节点已更新");
}

void maintenance(Session& s)
{
    int scope = s.pick("维修范围", {{1,"单个站台"},{2,"整站"}}, 1);
    int mode = s.pick("停靠状态", {{1,"维修通过不停"},{0,"恢复运营"}}, 1);
    if (mode > 1) throw std::runtime_error("状态应为 0 或 1");
    if (scope == 1) take(s.app.setPlatformMaintenance(s.node("选择站台", true), mode == 1));
    else if (scope == 2) take(s.app.setStationMaintenance(s.station(), mode == 1));
    else throw std::runtime_error("请选择 1 或 2");
    s.report("维修状态已更新，原有行驶路线保持不变。");
}

void walk(Session& s)
{
    auto id = WalkingEdgeId{static_cast<std::uint32_t>(s.number("通道编号", "新建填 0，已有编号可在按站点查询中查看", 0))};
    WalkingEdge edge;
    edge.name = s.ask("通道名称", "已有通道可输入 - 删除");
    if (id.isValid() && edge.name == "-") {
        s.confirm("删除通道 #" + std::to_string(id.value));
        take(s.app.removeWalk(id));
        return s.report("通道已删除");
    }
    edge.from = s.node("选择起点节点");
    edge.to = s.node("选择终点节点");
    edge.distanceMeters = s.number("步行距离（米）");
    edge.walkSeconds = s.number("步行时间（秒）");
    if (id.isValid()) take(s.app.updateWalk(id, edge));
    else id = take(s.app.addWalk(edge));
    s.report("已保存单向通道 #" + std::to_string(id.value));
}

void removeStation(Session& s)
{
    auto id = s.station();
    auto name = take(s.app.getStation(id)).name;
    auto plan = take(s.app.previewRemoveStation(id));
    std::ostringstream changes;
    changes << "永久撤销 " << name << " 及所属客运节点和相关步行通道。\n";
    for (const auto& p : plan.paths) {
        changes << "路径 #" << p.patternId.value << "  停靠 " << p.before.size() << " → " << p.after.size() << '\n';
    }
    try {
        s.confirm(changes.str());
    } catch (...) {
        s.app.cancelRemoval(plan.ticket);
        throw;
    }
    take(s.app.confirmRemoval(plan.ticket));
    s.report("站点已撤销。仍有道路引用的位置保留为途经点。");
}

} // namespace

Menu stationMenu()
{
    return {"站点管理", true, {
        {"新建站点", addStation}, {"站点改名", renameStation}, {"新建站台或出入口", addNode},
        {"节点改名或删除", editNode}, {"维修与恢复", maintenance}, {"步行通道", walk}, {"预览并撤站", removeStation}
    }};
}

} // namespace smarttransit::ui
