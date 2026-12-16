#include "Domain/TransitTables.h"

#include <iostream>

using namespace smarttransit;

TransitTables sampleTables()
{
    TransitTables db;
    db.stations.insert(StationId{1}, {"大学城"});
    db.stations.insert(StationId{2}, {"人民广场"});
    db.stationNodes.insert(StationNodeId{11}, {StationId{1}, NodeKind::Platform, "东站台"});
    db.stationNodes.insert(StationNodeId{21}, {StationId{2}, NodeKind::Platform, "北站台"});
    db.stationNodes.insert(StationNodeId{22}, {StationId{2}, NodeKind::EntranceExit, "A口"});
    db.walkingEdges.insert(WalkingEdgeId{1}, {StationNodeId{22}, StationNodeId{21}, "坡道", 80, 90});

    db.lines.insert(LineId{1}, {"夜1", 200});
    db.patterns.insert(RoutePatternId{1}, {LineId{1}, RouteDirection::Outbound});
    db.lineStops.insert(LineStopId{101}, {RoutePatternId{1}, StationNodeId{11}, 1});
    db.lineStops.insert(LineStopId{102}, {RoutePatternId{1}, StationNodeId{21}, 2});
    db.roadSegments.insert(RoadSegmentId{1}, {StationNodeId{11}, StationNodeId{21}, 2400, 360});
    db.routeEdges.insert(LineStopId{101}, {LineStopId{102}, {RoadSegmentId{1}}});

    db.servicePlans.insert(ServicePlanId{1}, {RoutePatternId{1}, 1});
    db.servicePeriods.insert(ServicePeriodId{1}, {ServicePlanId{1}, 22 * 3600, 25 * 3600, 1800});
    db.vehicles.insert(VehicleId{1}, {"B001", 60});
    db.trips.insert(TripId{1}, {ServicePeriodId{1}, VehicleId{1}, 1, 24 * 3600 + 1800});
    db.runRecords.insert(RunRecordId{1}, {TripId{1}, 60, 23, false});
    return db;
}

int main()
{
    auto db = sampleTables();
    auto error = db.validate();
    if (!error.empty()) {
        std::cerr << error << '\n';
        return 1;
    }

    const auto* stop = db.lineStops.find(LineStopId{102});
    const auto* node = db.stationNodes.find(stop->nodeId);
    std::cout << db.stations.find(node->stationId)->name << '\n';

    auto draft = db;
    draft.stations.update(StationId{2}, {"中心广场"});
    draft.stationNodes.erase(StationNodeId{11});
    std::cout << draft.validate() << '\n';
    std::cout << db.stations.find(StationId{2})->name << '\n';
}
