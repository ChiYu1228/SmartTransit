#include "OperationIndex.h"
#include "Domain/TransitTables.h"
#include <SmartTransit/Types/SimulationClock.h>

#include <algorithm>
#include <map>
#include <set>

namespace smarttransit {

std::string OperationIndex::addTrips(const TransitTables& data)
{
    std::map<TripId, RunRecordInfo> records;
    for (auto id : data.runRecords.keys()) {
        const auto& row = *data.runRecords.find(id);
        records[row.tripId] = {id, row};
    }

    struct Window {
        TripId trip;
        std::int64_t start;
        std::int64_t end;
    };
    std::map<VehicleId, std::vector<Window>> byVehicle;
    std::set<std::pair<RoutePatternId, std::int64_t>> slots;

    for (auto id : data.trips.keys()) {
        const auto& trip = *data.trips.find(id);
        auto plan = data.servicePeriods.find(trip.periodId)->planId;
        auto pattern = data.servicePlans.find(plan)->patternId;
        auto line = data.patterns.find(pattern)->lineId;
        const auto scheduled = SimulationClock::at(trip.serviceDay, trip.departureSeconds);
        if (!slots.emplace(pattern, scheduled).second) {
            return "运行路径 #" + std::to_string(pattern.value) + " 的同一发车点已排班";
        }

        TripInfo info{id, trip, pattern, line, {}, {}, {}};
        auto it = records.find(id);
        if (it != records.end()) info.record = it->second;
        if (!info.record || !info.record->record.cancelled) {
            const auto& points = timelines.find(pattern)->points;
            const auto duration = points[points.size() - 1].point.offsetSeconds;
            const int delay = info.record ? info.record->record.delaySeconds : 0;
            const auto start = scheduled + delay;
            if (start < 0) return "实际发车时刻早于模拟起点";
            info.departure = start;
            info.arrival = start + duration;
            byVehicle[trip.vehicleId].push_back({id, start, start + duration});
        }
        departures.insert(id, info);
    }

    // 区间左闭右开。前一趟到达的同一秒，车辆可接下一趟。
    for (auto& group : byVehicle) {
        auto& trips = group.second;
        std::sort(trips.begin(), trips.end(), [](const Window& a, const Window& b) {
            return a.start < b.start;
        });
        for (std::size_t i = 1; i < trips.size(); ++i) {
            if (trips[i].start < trips[i - 1].end) {
                return "车辆 " + data.vehicles.find(group.first)->fleetNumber +
                       " 的班次 #" + std::to_string(trips[i - 1].trip.value) +
                       " 与 #" + std::to_string(trips[i].trip.value) + " 时间重叠";
            }
        }
    }
    return {};
}

} // namespace smarttransit
