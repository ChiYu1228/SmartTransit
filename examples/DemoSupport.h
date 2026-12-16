#include <cstdlib>
#pragma once

#include <SmartTransit/SmartTransit.h>

#include <iostream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

// 为演示程序省去重复的错误检查。正式前端可根据 code 分别处理错误。
template <typename T>
T checked(smarttransit::Response<T> response)
{
    if (!response.ok()) throw std::runtime_error(response.message);
    return std::move(*response.data);
}

inline int runDemo(void (*example)(smarttransit::ISmartTransit&))
{
#ifdef _WIN32
    const auto previous = GetConsoleOutputCP();
    if (previous != 0) SetConsoleOutputCP(CP_UTF8);
#endif
    int result = 0;
    try {
        auto app = smarttransit::createSmartTransit();
        const char* password = std::getenv("SMARTTRANSIT_ADMIN_PASSWORD");
        if (!password || !*password) throw std::runtime_error("请设置 SMARTTRANSIT_ADMIN_PASSWORD");
        checked(app->login("admin", password));  // 独立内存示例使用课设演示账号
        example(*app);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        result = 1;
    }
    std::cout.flush();
#ifdef _WIN32
    if (previous != 0) SetConsoleOutputCP(previous);
#endif
    return result;
}
