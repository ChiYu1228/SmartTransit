cmake_minimum_required(VERSION 3.21)
project(BusSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 其他安装位置可在 CMake 中指定 CMAKE_PREFIX_PATH。
find_package(Qt6 REQUIRED COMPONENTS Widgets Network
    HINTS "D:/Qt/6.8.3/mingw_64" "C:/Qt/6.8.3/mingw_64")

qt_add_executable(BusSystem WIN32
    main.cpp
    Window.h
    Window.cpp
    BusMap.cpp
    Manage.cpp
    LineEditor.cpp
    Database.cpp
    StationAPI.cpp
    LineAPI.cpp
    Route.cpp
    RecordAPI.cpp
    UserAPI.cpp
)
qt_add_resources(BusSystem ui PREFIX "/" FILES style.qss)
# QtNetwork 仅用于本地口令摘要 QPasswordDigestor。
target_link_libraries(BusSystem PRIVATE Qt6::Widgets Qt6::Network)

if(MSVC)
    target_compile_options(BusSystem PRIVATE /utf-8)
endif()

if(WIN32)
    add_custom_command(TARGET BusSystem POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:BusSystem> $<TARGET_FILE_DIR:BusSystem>
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:BusSystem>/platforms
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::QWindowsIntegrationPlugin> $<TARGET_FILE_DIR:BusSystem>/platforms
        COMMAND_EXPAND_LISTS VERBATIM)
endif()
