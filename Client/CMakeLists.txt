add_library(SmartTransit.Client STATIC
    Client.h
    Client.cpp
    Passenger.cpp
    Stations.cpp
    Lines.cpp
    Operations.cpp
    Archives.cpp
)
target_include_directories(SmartTransit.Client PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SmartTransit.Client PUBLIC SmartTransit.Core)
