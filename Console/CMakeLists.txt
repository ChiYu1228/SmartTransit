add_executable(SmartTransit.Console main.cpp)
target_link_libraries(SmartTransit.Console PRIVATE SmartTransit.Client)

# 从普通终端启动时也能运行，无需把 CLion 自带的 MinGW 加进 PATH。
if(MINGW)
    target_link_options(SmartTransit.Console PRIVATE -static)
endif()

if(WIN32)
    target_link_libraries(SmartTransit.Console PRIVATE shell32)
endif()
