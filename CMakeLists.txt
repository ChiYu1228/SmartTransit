cmake_minimum_required(VERSION 3.22)
project(SmartTransit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

if(MSVC)
    # 课堂演示电脑可能没有安装运行库。所有 MSVC 目标统一静态链接。
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()

# 郑州示例的校验和按原始字节计算，复制时保留换行。
foreach(sample IN ITEMS RiverCity.stbus RiverCity.stbus.map)
    configure_file(examples/${sample} "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/examples/${sample}" COPYONLY)
endforeach()

add_subdirectory(Core)
add_subdirectory(Client)
add_subdirectory(Console)

# 独立业务示例与正式前端一样，只通过公共头文件调用核心库。
add_executable(SmartTransit.StationDemo EXCLUDE_FROM_ALL examples/StationServiceDemo.cpp)
add_executable(SmartTransit.LineDemo EXCLUDE_FROM_ALL examples/LineDemo.cpp)
add_executable(SmartTransit.OperationDemo EXCLUDE_FROM_ALL examples/OperationDemo.cpp)
add_executable(SmartTransit.JourneyDemo EXCLUDE_FROM_ALL examples/JourneyDemo.cpp)
foreach(demo IN ITEMS SmartTransit.StationDemo SmartTransit.LineDemo SmartTransit.OperationDemo SmartTransit.JourneyDemo)
    target_link_libraries(${demo} PRIVATE SmartTransit.Core)
    if(MINGW)
        target_link_options(${demo} PRIVATE -static)
    endif()
endforeach()

# 没有 MFC 时仍能独立开发、调试核心库和控制台。
if(WIN32 AND MSVC)
    find_package(MFC QUIET)
endif()
option(SMARTTRANSIT_BUILD_DESKTOP "Build the Windows MFC desktop application" ${MFC_FOUND})

if(SMARTTRANSIT_BUILD_DESKTOP)
    if(NOT MFC_FOUND)
        message(FATAL_ERROR "SmartTransit.Desktop requires MSVC with MFC. Select an MSVC toolchain with MFC or set SMARTTRANSIT_BUILD_DESKTOP=OFF.")
    endif()
    add_subdirectory(Desktop)
else()
    message(STATUS "SmartTransit.Desktop disabled. Core and Console are available.")
endif()
