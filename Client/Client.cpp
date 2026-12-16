#include "Client.h"

#include <filesystem>
#include <iomanip>
#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace smarttransit::ui {
namespace {
struct Cancelled {};

std::filesystem::path dataDirectory()
{
#ifdef _WIN32
    wchar_t path[32768] = {};
    const auto length = GetModuleFileNameW(nullptr, path, 32768);
    if (length > 0 && length < 32768) return std::filesystem::path(path).parent_path() / "data";
#endif
    return std::filesystem::current_path() / "data";
}
}

std::string defaultFile() { return (dataDirectory() / "SmartTransit.stbus").u8string(); }
std::string defaultBackup() { return (dataDirectory() / "backup.stbus").u8string(); }

OpenOptions startOptions(const std::vector<std::string>& args)
{
    OpenOptions options{StorageMode::File, defaultFile(), true};
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--demo" || args[i] == "--showcase") {
            options.mode = StorageMode::Memory;
            options.file.clear();
        } else if (args[i] == "--city") {
            auto sample = dataDirectory().parent_path() / "examples" / "RiverCity.stbus";
            options = {StorageMode::Memory, sample.u8string(), false};
        } else if (args[i] == "--empty") options.sampleIfEmpty = false;
        else if (args[i] == "--mysql") options.mode = StorageMode::MySQL;
        else if (args[i] == "--file" && i + 1 < args.size()) {
            options.mode = StorageMode::File;
            options.file = args[++i];
        } else throw std::runtime_error("可用参数  --demo  --city  --empty  --file <存档路径>  --mysql");
    }
    return options;
}

const std::vector<Menu>& menus()
{
    static const std::vector<Menu> items = {
        passengerMenu(), stationMenu(), lineMenu(), vehicleMenu(), archiveMenu()
    };
    return items;
}

void Session::run(const Command& item)
{
    title_ = item.title;
    try {
        item.execute(*this);
    } catch (const Cancelled&) {
        return;
    } catch (const std::exception& e) {
        view.show("操作未完成", e.what());
    }
}

std::string Session::ask(const std::string& title, const std::string& context,
                         const std::string& initial, bool secret)
{
    auto reply = view.read(title, context, initial, secret);
    if (!reply) throw Cancelled{};
    return *reply;
}

int Session::number(const std::string& title, const std::string& context, int initial)
{
    auto text = ask(title, context, initial < 0 ? "" : std::to_string(initial));
    std::istringstream in(text);
    int value = 0;
    if (!(in >> value) || value < 0 || !(in >> std::ws).eof()) throw std::runtime_error("请输入非负整数");
    return value;
}

int Session::time(const std::string& title, const std::string& initial)
{
    return parseTime(ask(title, "输入时:分或时:分:秒。次日凌晨一点可写作 25:00。", initial));
}

void Session::confirm(const std::string& details)
{
    auto text = ask("确认操作", details + "\n\n输入 YES 确认，取消则保留原数据。");
    if (text != "YES") throw Cancelled{};
}

void Session::report(const std::string& text)
{
    view.show(title_, text.empty() ? "暂无数据" : text);
}

void Session::login()
{
    const auto info = "乘客  passenger\n管理员  admin\n密码请在启动前设置，详见 README。";
    auto account = ask("登录账号", info, "passenger");
    auto password = ask("密码", info, {}, true);
    auto role = take(app.login(account, password));
    view.show("登录成功", role == Role::Administrator ? "当前身份为管理员" : "当前身份为乘客");
}

std::string timeText(std::int64_t seconds)
{
    std::ostringstream out;
    if (seconds >= 86400) out << "第" << seconds / 86400 + 1 << "天 ";
    out << std::setfill('0') << std::setw(2) << seconds / 3600 % 24 << ':'
        << std::setw(2) << seconds / 60 % 60 << ':' << std::setw(2) << seconds % 60;
    return out.str();
}

int parseTime(const std::string& text)
{
    std::istringstream in(text);
    char colon;
    int h = 0, m = 0, s = 0;
    if (!(in >> h >> colon >> m) || colon != ':') throw std::runtime_error("请输入时:分");
    if (in.peek() == ':') {
        in.get();
        if (!(in >> s)) throw std::runtime_error("秒数无效");
    }
    const auto total = 3600LL * h + 60LL * m + s;
    if (!(in >> std::ws).eof() || h < 0 || m < 0 || m > 59 || s < 0 || s > 59 ||
        total > (std::numeric_limits<int>::max)()) throw std::runtime_error("时刻超出范围");
    return static_cast<int>(total);
}

std::string directionText(RouteDirection direction)
{
    switch (direction) {
    case RouteDirection::Outbound: return "上行";
    case RouteDirection::Inbound: return "下行";
    case RouteDirection::Loop: return "环线";
    case RouteDirection::InnerLoop: return "内环";
    case RouteDirection::OuterLoop: return "外环";
    }
    return {};
}

std::string tripText(const TripInfo& trip)
{
    std::ostringstream s;
    s << '#' << trip.id.value << "  " << timeText(trip.trip.departureSeconds)
      << "  线路#" << trip.lineId.value << "  路径#" << trip.patternId.value
      << "  车辆#" << trip.trip.vehicleId.value;
    if (!trip.departure) s << "  取消";
    else if (trip.record && trip.record->record.delaySeconds != 0) s << "  实发 " << timeText(*trip.departure);
    return s.str();
}

static std::string optionList(const std::vector<Option>& options)
{
    std::ostringstream out;
    for (const auto& option : options) out << option.id << "  " << option.label << '\n';
    return out.str();
}

std::optional<std::string> Screen::select(const std::string& title,
                                          const std::vector<Option>& options, int initial)
{
    return read(title,optionList(options),initial<0?"":std::to_string(initial),false);
}

std::string Session::choose(const std::string& title,const std::vector<Option>& options,int initial)
{
    if (options.empty()) throw std::runtime_error("暂无可选项");
    auto answer=view.select(title,options,initial);
    if (!answer) throw Cancelled{};
    return *answer;
}

std::uint32_t Session::pick(const std::string& title,const std::vector<Option>& options,int initial)
{
    auto answer=choose(title,options,initial);
    for (const auto& item : options)
        if (answer==std::to_string(item.id)) return item.id;
    throw std::runtime_error("请选择列表中的编号");
}

StationId Session::station(const std::string& title)
{
    std::vector<Option> options;
    for (const auto& s : take(app.searchStations()))
        options.push_back({s.id.value,s.name+(s.underMaintenance?"（维修）":"")});
    auto choice=choose(title+" · 编号或名称",options);
    if (choice.empty()) throw std::runtime_error("请指定站点");
    auto matches = take(app.searchStations(choice));
    for (const auto& item : take(app.searchStations())) {
        if (choice == std::to_string(item.id.value)) return item.id;
    }
    if (matches.size() == 1) return matches.front().id;
    throw std::runtime_error(matches.empty() ? "未找到站点" : "匹配到多个站点，请使用编号");
}

std::vector<Option> Session::nodeOptions(bool platformsOnly)
{
    std::vector<Option> options;
    for (const auto& s : take(app.searchStations())) {
        for (const auto& n : take(app.nodesAt(s.id))) {
            if (platformsOnly && n.kind != NodeKind::Platform) continue;
            options.push_back({n.id.value,s.name+" / "+n.name+(n.open?"":"（停用）")});
        }
    }
    return options;
}

std::string Session::nodeList(bool platformsOnly)
{
    return optionList(nodeOptions(platformsOnly));
}

StationNodeId Session::node(const std::string& title, bool platformsOnly)
{
    return StationNodeId{pick(title,nodeOptions(platformsOnly))};
}

LineId Session::line()
{
    auto lines = take(app.searchLines());
    std::vector<Option> options;
    for (const auto& l : lines) options.push_back({l.id.value,l.number});
    const auto number=choose("线路名称或路号",options);
    for (const auto& l : lines) if (l.number == number) return l.id;
    for (const auto& l : lines) if (std::to_string(l.id.value) == number) return l.id;
    auto matches = take(app.searchLines(number));
    if (!number.empty() && matches.size() == 1) return matches[0].id;
    throw std::runtime_error("请填写完整路号或编号");
}

RoutePatternId Session::pattern()
{
    auto info = take(app.getLine(line()));
    std::vector<Option> options;
    for (const auto& p : info.patterns) {
        auto text=directionText(p.direction)+"   "+p.stops.front().stationName+" → "+p.stops.back().stationName;
        options.push_back({p.id.value,text});
    }
    return RoutePatternId{pick("选择运行路径",options,static_cast<int>(info.patterns.at(0).id.value))};
}

TripInfo Session::trip()
{
    int day = number("运营日", "第 1 天为周一", 1);
    auto trips = take(app.tripsOnDay(day));
    std::vector<Option> options;
    for (const auto& t : trips) options.push_back({t.id.value,tripText(t)});
    auto id=pick("选择班次",options);
    for (const auto& t : trips) if (t.id.value == static_cast<std::uint32_t>(id)) return t;
    throw std::runtime_error("未找到该运营日的班次");
}

} // namespace smarttransit::ui
