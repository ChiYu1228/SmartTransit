enable_language(RC)
set(CMAKE_MFC_FLAG 1)

add_executable(SmartTransit.Desktop WIN32
    App.cpp
    InputDialog.h
    InputDialog.cpp
    Resources.h
    Transit.rc
    Canvas.h
    Canvas.cpp
    CityMap.h
    CityMap.cpp
    MapView.cpp
    Streets.cpp
    SidePanel.cpp
    JourneyView.cpp
    Controls.cpp
    Pages.cpp
    RouteView.cpp
    MainFrame.h
    RouteGeometry.h
    MainFrame.cpp
)

target_compile_definitions(SmartTransit.Desktop PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
target_link_libraries(SmartTransit.Desktop PRIVATE SmartTransit.Client shell32 gdiplus msimg32)

# 使用 Unicode MFC 的窗口入口。
target_link_options(SmartTransit.Desktop PRIVATE /ENTRY:wWinMainCRTStartup)
