#include "SampleData.h"
#include "Domain/TransitTables.h"

#include <vector>

namespace smarttransit {
namespace {

// 示例只向空副本填表。和用户导入的数据一样，最后一次性校验并建立运行索引。
class Sample {
public:
    explicit Sample(TransitTables& tables) : db(tables) {}

    StationId station(const std::string& name)
    {
        StationId id{db.allocateId()};
        db.stations.insert(id, {name});
        return id;
    }

    StationNodeId node(StationId stationId, const std::string& name, NodeKind kind = NodeKind::Platform)
    {
        StationNodeId id{db.allocateId()};
        db.stationNodes.insert(id, {stationId, kind, name});
        return id;
    }

    void walk(StationNodeId a, StationNodeId b, const std::string& name, int meters, int seconds)
    {
        db.walkingEdges.insert(WalkingEdgeId{db.allocateId()}, {a, b, name, meters, seconds});
    }

    LineId line(const std::string& number)
    {
        LineId id{db.allocateId()};
        db.lines.insert(id, {number, 200});
        return id;
    }

    // 每个方向按给定站序和区间用时铺设有向道路。环线最后一个区间回到首站。
    void route(LineId lineId, RouteDirection direction, const std::vector<StationNodeId>& nodes,
               const std::vector<int>& minutes, int firstMinute, int count = 4)
    {
        RoutePatternId pattern{db.allocateId()};
        db.patterns.insert(pattern, {lineId, direction});
        std::vector<LineStopId> stops;
        for (auto nodeId : nodes) {
            LineStopId stop{db.allocateId()};
            stops.push_back(stop);
            db.lineStops.insert(stop, {pattern, nodeId, static_cast<int>(stops.size())});
        }
        for (std::size_t i = 0; i < minutes.size(); ++i) {
            auto j = (i + 1) % nodes.size();
            RoadSegmentId road;
            for (auto id : db.roadSegments.keys()) {
                const auto& r = *db.roadSegments.find(id);
                if (r.from == nodes[i] && r.to == nodes[j]) road = id;
            }
            if (!road.isValid()) {
                road = RoadSegmentId{db.allocateId()};
                db.roadSegments.insert(road, {nodes[i], nodes[j], minutes[i] * 400, minutes[i] * 60});
            }
            db.routeEdges.insert(stops[i], {stops[j], {road}});
        }

        const auto name = db.lines.find(lineId)->number + "-" + std::to_string(++serial);
        VehicleId vehicle{db.allocateId()};
        db.vehicles.insert(vehicle, {name, 60});
        ServicePlanId plan{db.allocateId()};
        ServicePeriodId period{db.allocateId()};
        db.servicePlans.insert(plan, {pattern, 1});
        const int start = firstMinute * 60;
        const int interval = 30 * 60;
        db.servicePeriods.insert(period, {plan, start, start + count * interval, interval});
        for (int i = 0; i < count; ++i) {
            TripId trip{db.allocateId()};
            db.trips.insert(trip, {period, vehicle, 1, start + i * interval});
            if (i == 0) {
                db.runRecords.insert(RunRecordId{db.allocateId()}, {trip, 0, 18 + serial, false});
            }
            if (i == 1 && serial == 1) db.runRecords.insert(RunRecordId{db.allocateId()}, {trip, 180, 42, false});
            if (i == 2 && serial == 2) db.runRecords.insert(RunRecordId{db.allocateId()}, {trip, 0, 0, true});
        }
    }

private:
    TransitTables& db;
    int serial = 0;
};

} // namespace

void fillSample(TransitTables& draft)
{
    Sample s(draft);
    auto campus = s.station("大学城");
    auto plaza = s.station("人民广场");
    auto museum = s.station("博物馆");
    auto library = s.station("图书馆");
    auto stadium = s.station("体育馆");
    auto park = s.station("湖滨公园");
    auto rail = s.station("火车站");
    auto hospital = s.station("市医院");
    auto a = s.node(campus, "大学城站台");
    auto south = s.node(plaza, "南站台");
    auto north = s.node(plaza, "北站台");
    auto east = s.node(plaza, "东站台");
    auto m = s.node(museum, "博物馆站台");
    auto b = s.node(library, "图书馆站台");
    auto gym = s.node(stadium, "体育馆站台");
    auto lake = s.node(park, "公园站台");
    auto train = s.node(rail, "火车站站台");
    auto clinic = s.node(hospital, "医院站台");
    auto gate = s.node(campus, "东门", NodeKind::EntranceExit);
    s.walk(gate, a, "进站通道", 80, 60);
    s.walk(a, gate, "出站通道", 80, 60);
    s.walk(south, north, "南北通道", 240, 180);
    s.walk(north, south, "北南通道", 240, 180);
    s.walk(south, east, "东侧通道", 400, 240);
    s.walk(east, south, "南侧通道", 400, 240);

    const int eight = 8 * 60;
    s.route(s.line("1路"), RouteDirection::Outbound, {a, south}, {5}, eight);
    s.route(s.line("2路"), RouteDirection::Outbound, {a, north}, {6}, eight);
    auto three = s.line("3路");
    s.route(three, RouteDirection::Outbound, {north, m, b}, {3, 4}, eight + 7);
    s.route(three, RouteDirection::Inbound, {b, m, north}, {4, 3}, eight + 16);
    s.route(s.line("4路"), RouteDirection::Outbound, {east, b}, {2}, eight + 9);
    s.route(s.line("5路"), RouteDirection::Outbound, {a, b}, {22}, eight);
    s.route(s.line("环6路"), RouteDirection::Loop, {a, gym, lake, train}, {4, 5, 5, 6}, eight + 2);
    auto seven = s.line("7路");
    s.route(seven, RouteDirection::Outbound, {b, clinic, train}, {6, 5}, eight + 15);
    s.route(seven, RouteDirection::Inbound, {train, clinic, b}, {5, 6}, eight + 5);
    s.route(s.line("夜8路"), RouteDirection::Outbound, {train, a, south}, {6, 5}, 23 * 60 + 30, 3);
}

} // namespace smarttransit
