#pragma once

#include <SmartTransit/SmartTransit.h>

#include <sstream>
#include <stdexcept>
#include <utility>

namespace smarttransit::ui {

// 业务编号不一定连续，列表下标只用于显示。
struct Option {
    std::uint32_t id;
    std::string label;
};

// 控制台按编号输入，窗口可以直接点选。两者仍调用同一条命令。
class Screen {
public:
    virtual ~Screen() = default;
    virtual std::optional<std::string> read(const std::string& title, const std::string& context,
                                             const std::string& initial, bool secret) = 0;
    virtual void show(const std::string& title, const std::string& text) = 0;
    virtual std::optional<std::string> select(const std::string& title,
                                             const std::vector<Option>& options, int initial);
};

template <typename T>
T take(Response<T> result)
{
    if (!result.ok()) throw std::runtime_error(result.message);
    return std::move(*result.data);
}

class Session;
struct Command {
    std::string title;
    void (*execute)(Session&);
};

struct Menu {
    std::string title;
    bool admin;
    std::vector<Command> commands;
};

class Session {
public:
    Session(ISmartTransit& core, Screen& screen) : app(core), view(screen) {}

    ISmartTransit& app;
    Screen& view;

    void run(const Command& item);
    std::string ask(const std::string& title, const std::string& context = {},
                    const std::string& initial = {}, bool secret = false);
    int number(const std::string& title, const std::string& context = {}, int initial = -1);
    std::uint32_t pick(const std::string& title, const std::vector<Option>& options, int initial=-1);
    int time(const std::string& title, const std::string& initial = "08:00");
    void confirm(const std::string& details);
    void report(const std::string& text);
    void login();

    StationId station(const std::string& title = "选择站点");
    StationNodeId node(const std::string& title, bool platformsOnly = false);
    LineId line();
    RoutePatternId pattern();
    TripInfo trip();
    std::string nodeList(bool platformsOnly);

private:
    std::string title_;
    std::string choose(const std::string& title,const std::vector<Option>& options,int initial=-1);
    std::vector<Option> nodeOptions(bool platformsOnly);
};

const std::vector<Menu>& menus();
Menu passengerMenu();
Menu stationMenu();
Menu lineMenu();
Menu vehicleMenu();
Menu archiveMenu();
std::string timeText(std::int64_t seconds);
int parseTime(const std::string& text);
std::string directionText(RouteDirection direction);
std::string tripText(const TripInfo& trip);
std::string describeJourney(const Journey& journey);
std::string defaultFile();
std::string defaultBackup();
OpenOptions startOptions(const std::vector<std::string>& args);

} // namespace smarttransit::ui
