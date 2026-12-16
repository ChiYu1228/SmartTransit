add_library(SmartTransit.Core STATIC
    include/SmartTransit/SmartTransit.h
    include/SmartTransit/Interface/ISmartTransit.h
    include/SmartTransit/DTO/SystemInfo.h
    include/SmartTransit/DTO/Network.h
    include/SmartTransit/DTO/Line.h
    include/SmartTransit/DTO/Operation.h
    include/SmartTransit/DTO/Journey.h
    include/SmartTransit/DTO/Workspace.h
    include/SmartTransit/Types/SimulationClock.h
    include/SmartTransit/Types/Id.h
    include/SmartTransit/Types/Response.h
    src/Bootstrap.cpp
    src/Application/TransitApplication.h
    src/Application/TransitApplication.cpp
    src/Application/StationApi.cpp
    src/Application/RoadApi.cpp
    src/Application/LineApi.cpp
    src/Application/LineDraft.cpp
    src/Application/ScheduleApi.cpp
    src/Application/TripApi.cpp
    src/Application/RunRecordApi.cpp
    src/Application/JourneyApi.cpp
    src/Application/WorkspaceApi.cpp
    src/Application/SampleData.h
    src/Application/SampleData.cpp
    src/Ports/TransitStore.h
    src/Infrastructure/File/Snapshot.h
    src/Infrastructure/File/Snapshot.cpp
    src/Infrastructure/File/FileStore.cpp
    src/Infrastructure/MySQL/MySqlStore.cpp
    src/DataStructure/SeqList.hpp
    src/DataStructure/HashTable.hpp
    src/DataStructure/ArrayDeque.hpp
    src/DataStructure/MinHeap.hpp
    src/DataStructure/AdjacencyGraph.hpp
    src/Domain/Station/Station.h
    src/Domain/Station/StationService.h
    src/Domain/Station/StationService.cpp
    src/Domain/Station/StopRemoval.cpp
    src/Domain/Line/BusLine.h
    src/Domain/Line/RoadNetwork.h
    src/Domain/Line/RoadNetwork.cpp
    src/Domain/Line/LineService.h
    src/Domain/Line/LineService.cpp
    src/Domain/Operation/Operations.h
    src/Domain/Operation/OperationIndex.h
    src/Domain/Operation/OperationIndex.cpp
    src/Domain/Operation/TripTimeline.cpp
    src/Domain/Routing/PassengerNetwork.h
    src/Domain/Routing/PassengerNetwork.cpp
    src/Domain/Routing/JourneyPlanner.h
    src/Domain/Routing/JourneyPlanner.cpp
    src/Domain/Routing/JourneyResult.cpp
    src/Domain/TransitTables.h
    src/Domain/TransitTables.cpp
)

target_include_directories(SmartTransit.Core PUBLIC include PRIVATE src)
target_compile_definitions(SmartTransit.Core PRIVATE SMARTTRANSIT_VERSION="${PROJECT_VERSION}")

if(WIN32)
    target_link_libraries(SmartTransit.Core PRIVATE odbc32)
endif()
