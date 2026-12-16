#include "Client.h"

namespace smarttransit::ui {
namespace {

std::string vehicleList(Session& s)
{
    std::ostringstream out;
    for (const auto& v : take(s.app.searchVehicles())) {
        out << v.id.value << "  " << v.fleetNumber << "  核载 " << v.capacity << " 人\n";
    }
    return out.str();
}

void vehicles(Session& s)
{
    VehicleId id{static_cast<std::uint32_t>(s.number("车辆编号", "新车填 0\n" + vehicleList(s), 0))};
    VehicleInfo old{{}, "", 60};
    if (id.isValid()) old = take(s.app.getVehicle(id));
    auto number = s.ask("车辆自编号", "输入 - 删除未排班的车辆", old.fleetNumber);
    if (id.isValid() && number == "-") {
        s.confirm("删除车辆 " + old.fleetNumber);
        take(s.app.removeVehicle(id));
        return s.report("车辆已删除");
    }
    int capacity = s.number("核载人数", {}, old.capacity);
    if (id.isValid()) take(s.app.updateVehicle(id, number, capacity));
    else id = take(s.app.addVehicle(number, capacity));
    s.report("已保存车辆 #" + std::to_string(id.value));
}

std::string planList(Session& s)
{
    std::ostringstream out;
    for (const auto& plan : take(s.app.servicePlans())) {
        out << "计划#" << plan.id.value << "  路径#" << plan.patternId.value << "  星期" << plan.weekday << '\n';
        for (const auto& p : plan.periods) {
            out << "  时段#" << p.id.value << "  " << timeText(p.startSeconds) << " 至 " << timeText(p.endSeconds)
                << "  每 " << p.headwaySeconds << " 秒\n";
        }
    }
    return out.str();
}

std::string periodTime(int seconds)
{
    const auto label = timeText(seconds);
    return seconds < 86400 ? label : std::to_string(seconds / 3600) + label.substr(label.size() - 6);
}

void plans(Session& s)
{
    ServicePlanId id{static_cast<std::uint32_t>(s.number("选择计划编号", "新计划填 0\n" + planList(s), 0))};
    auto draft = take(s.app.editServicePlan(id));
    if (!id.isValid()) {
        draft.patternId = s.pattern();
        draft.weekday = s.pick("星期几", {{1,"周一"},{2,"周二"},{3,"周三"},{4,"周四"},{5,"周五"},{6,"周六"},{7,"周日"}}, 1);
    }
    int action = id.isValid() ? s.pick("操作", {{1,"编辑时段"},{2,"新增时段"},{3,"删除时段"},{4,"删除计划"}}, 1) : 2;
    if (action == 4) {
        s.confirm("删除计划和所属时段。已有班次的计划不能删除。");
        take(s.app.removeServicePlan(id, draft.version));
        return s.report("运营计划已删除");
    }
    if (action < 1 || action > 3) throw std::runtime_error("操作无效");
    std::size_t index = draft.periods.size();
    if (action != 2) {
        auto period = s.number("时段编号", planList(s), static_cast<int>(draft.periods.at(0).id.value));
        for (std::size_t i = 0; i < draft.periods.size(); ++i) {
            if (draft.periods[i].id.value == static_cast<std::uint32_t>(period)) index = i;
        }
        if (index == draft.periods.size()) throw std::runtime_error("时段不属于该计划");
    }
    if (action == 3) {
        s.confirm("删除选中的发车时段");
        draft.periods.erase(draft.periods.begin() + static_cast<std::ptrdiff_t>(index));
    } else {
        if (action == 2) draft.periods.push_back({28800, 32400, 600});
        auto& p = draft.periods[index];
        p.startSeconds = s.time("首班发车", periodTime(p.startSeconds));
        p.endSeconds = s.time("时段结束（不包含此刻）", periodTime(p.endSeconds));
        p.headwaySeconds = s.number("发车间隔（秒）", {}, p.headwaySeconds);
    }
    auto result = take(s.app.saveServicePlan(draft));
    s.report("已保存计划 #" + std::to_string(result.id.value) + "。选择批量排班分配车辆。");
}

void batch(Session& s)
{
    ServicePlanId id{static_cast<std::uint32_t>(s.number("选择计划编号", planList(s)))};
    auto plan = take(s.app.editServicePlan(id));
    int day = s.number("运营日", "第 1 天为周一，所选计划为星期" + std::to_string(plan.weekday), plan.weekday);
    auto group = take(s.app.generateTrips(id, day));
    if (group.trips.empty()) return s.report("所有发车点已有班次");
    std::ostringstream details;
    details << "待安排 " << group.trips.size() << " 趟，" << timeText(group.trips.front().departureSeconds)
            << " 至 " << timeText(group.trips.back().departureSeconds) << "\n"
            << "输入一个或多个车辆编号，用空格分隔，按顺序轮换。\n" << vehicleList(s);
    std::istringstream in(s.ask("分配车辆", details.str()));
    std::vector<VehicleId> ids;
    int value;
    while (in >> value) {
        if (value <= 0) throw std::runtime_error("车辆编号必须是正整数");
        ids.emplace_back(static_cast<std::uint32_t>(value));
    }
    if (ids.empty() || !in.eof()) throw std::runtime_error("请填写有效车辆编号");
    for (std::size_t i = 0; i < group.trips.size(); ++i) group.trips[i].vehicleId = ids[i % ids.size()];
    s.confirm("将整批保存 " + std::to_string(group.trips.size()) + " 趟车。如有冲突，整批退回。");
    auto saved = take(s.app.saveTrips(group));
    s.report("已保存 " + std::to_string(saved.size()) + " 趟" + (group.more ? "，可继续生成下一批。" : "。"));
}

void editTrip(Session& s)
{
    auto trip = s.trip();
    auto id = s.number("更换车辆", "输入 0 删除该班次\n" + vehicleList(s), static_cast<int>(trip.trip.vehicleId.value));
    if (id == 0) {
        s.confirm("删除班次 #" + std::to_string(trip.id.value));
        take(s.app.removeTrip(trip.id));
    } else {
        trip.trip.vehicleId = VehicleId{static_cast<std::uint32_t>(id)};
        trip.trip.departureSeconds = s.time("计划发车", periodTime(trip.trip.departureSeconds));
        take(s.app.updateTrip(trip.id, trip.trip));
    }
    s.report("班次已更新");
}

void editRecord(Session& s)
{
    auto trip = s.trip();
    int action = s.number("运行记录", tripText(trip) + "\n1 登记或更正   2 标记班次取消   3 删除记录", 1);
    if (action == 3) {
        if (!trip.record) throw std::runtime_error("本班没有运行记录");
        s.confirm("删除汇总后班次恢复按计划运行，将重新检查车辆占用。");
        take(s.app.removeRunRecord(trip.record->id));
        return s.report("已删除运行记录");
    }
    RunRecord record{trip.id};
    if (action == 2) {
        s.confirm("取消该班次并将累计上车人次清零");
        record.cancelled = true;
    } else if (action == 1) {
        if (trip.record) record = trip.record->record;
        auto text = s.ask("发车偏移（秒）", "早发用负数，晚发用正数", std::to_string(record.delaySeconds));
        std::istringstream in(text);
        if (!(in >> record.delaySeconds) || !(in >> std::ws).eof()) throw std::runtime_error("偏移必须是整数");
        record.boardings = s.number("累计上车人次", {}, record.boardings);
        record.cancelled = false;
    } else throw std::runtime_error("请选择 1 至 3");
    auto id = take(s.app.saveRunRecord(record));
    s.report("已保存运行记录 #" + std::to_string(id.value));
}

} // namespace

Menu vehicleMenu()
{
    return {"车辆运营", true, {
        {"车辆档案", vehicles}, {"运营计划与时段", plans}, {"批量排班", batch},
        {"调整或删除班次", editTrip}, {"登记与更正运行记录", editRecord}
    }};
}

} // namespace smarttransit::ui
