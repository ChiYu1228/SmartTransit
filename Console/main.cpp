#include "Client.h"

#include <algorithm>
#include <filesystem>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

using namespace smarttransit;
using namespace smarttransit::ui;

namespace {

class Terminal final : public Screen {
public:
    std::optional<std::string> read(const std::string& title, const std::string& context,
                                    const std::string& initial, bool secret) override
    {
        if (!context.empty()) std::cout << context << '\n';
        std::cout << title;
        if (!initial.empty()) std::cout << " [" << initial << "]";
        std::cout << " > " << std::flush;
#ifdef _WIN32
        auto input = GetStdHandle(STD_INPUT_HANDLE);
        DWORD mode = 0;
        bool hide = secret && GetConsoleMode(input, &mode) && SetConsoleMode(input, mode & ~ENABLE_ECHO_INPUT);
#else
        (void)secret;
#endif
        std::string line;
        bool ok = static_cast<bool>(std::getline(std::cin, line));
#ifdef _WIN32
        if (hide) {
            SetConsoleMode(input, mode);
            std::cout << '\n';
        }
#endif
        if (!ok || line == "q") return std::nullopt;
        return line.empty() ? initial : line;
    }

    void show(const std::string& title, const std::string& text) override
    {
        std::cout << "\n── " << title << " ──\n" << text << "\n\n";
    }
};

void runMenu(Session& s, const Menu& menu)
{
    while (std::cin) {
        std::cout << "\n" << menu.title << "    0 返回\n";
        for (std::size_t i = 0; i < menu.commands.size(); ++i) {
            std::cout << "  " << i + 1 << "  " << menu.commands[i].title << '\n';
        }
        auto value = s.view.read("操作", {}, {}, false);
        if (!value || *value == "0") break;
        for (std::size_t i = 0; i < menu.commands.size(); ++i) {
            if (*value == std::to_string(i + 1)) s.run(menu.commands[i]);
        }
    }
}

void interactive(Session& s)
{
    const auto& groups = menus();
    std::cout << "回车接受默认值，输入 q 可取消。登录演示账号可切换权限。\n";
    while (std::cin) {
        auto stats = take(s.app.networkStats());
        const auto role = stats.role == Role::Administrator ? "管理员" : stats.role == Role::Passenger ? "乘客" : "访客";
        std::cout << "\n" << role << "  ·  " << stats.lines << " 条线路  " << stats.stations << " 个站点\n";
        for (std::size_t i = 0; i < groups.size(); ++i) {
            if (!groups[i].admin || stats.role == Role::Administrator) {
                std::cout << "  " << i + 1 << "  " << groups[i].title << '\n';
            }
        }
        auto reply = s.view.read("9 登录或切换账号   8 退出账号   0 关闭", {}, {}, false);
        if (!reply || *reply == "0") break;
        if (*reply == "9") s.run({"登录", [](Session& session) { session.login(); }});
        else if (*reply == "8") take(s.app.logout());
        else {
            for (std::size_t i = 0; i < groups.size(); ++i) {
                if (*reply != std::to_string(i + 1)) continue;
                if (groups[i].admin && stats.role != Role::Administrator) std::cout << "请先登录管理员账号\n";
                else runMenu(s, groups[i]);
            }
        }
    }
}

void showcase(ISmartTransit& app)
{
    auto counts = take(app.networkStats());
    std::cout << counts.lines << " 条线路，" << counts.stations << " 个站点，"
              << counts.vehicles << " 辆车，" << counts.trips << " 个班次\n";
    auto campus = take(app.searchStations("大学城")).at(0).id;
    auto library = take(app.searchStations("图书馆")).at(0).id;
    auto options = take(app.planJourney({campus, library, SimulationClock::at(1, 28800)}));
    std::cout << "\n周一 08:00  大学城 → 图书馆\n";
    for (std::size_t i = 0; i < options.size(); ++i) {
        std::cout << (i ? "\n备选  " : "首选  ") << describeJourney(options[i]);
    }
    auto stats = take(app.operationStats(1));
    std::cout << "\n已登记 " << stats.recorded << " 趟，延误 " << stats.delayed << " 趟，取消 "
              << stats.cancelled << " 趟，上车 " << stats.boardings << " 人次\n";
}

} // namespace

int main(int argc, char** argv)
{
    std::vector<std::string> args(argv + 1, argv + argc);
#ifdef _WIN32
    const auto oldIn = GetConsoleCP();
    const auto oldOut = GetConsoleOutputCP();
    if (oldIn) SetConsoleCP(CP_UTF8);
    if (oldOut) SetConsoleOutputCP(CP_UTF8);
    int count = 0;
    auto wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide) {
        args.clear();
        for (int i = 1; i < count; ++i) args.push_back(std::filesystem::path(wide[i]).u8string());
        LocalFree(wide);
    }
#endif
    int code = 0;
    try {
        const bool preview = std::find(args.begin(), args.end(), "--showcase") != args.end();
        const auto options = preview ? OpenOptions{} : startOptions(args);
        auto app = take(openSmartTransit(options));
        auto info = take(app->systemInfo());
        std::cout << info.name << " v" << info.appVersion << '\n';
        if (preview) showcase(*app);
        else {
            if (options.mode == StorageMode::File) std::cout << "自动保存  " << options.file << '\n';
            else std::cout << (options.mode == StorageMode::MySQL ? "MySQL 存档\n" : "内存演示，退出后不保留修改\n");
            Terminal screen;
            Session session(*app, screen);
            interactive(session);
        }
    } catch (const std::exception& e) {
        std::cerr << "运行失败  " << e.what() << '\n';
        code = 1;
    }
    std::cout.flush();
#ifdef _WIN32
    if (oldIn) SetConsoleCP(oldIn);
    if (oldOut) SetConsoleOutputCP(oldOut);
#endif
    return code;
}
