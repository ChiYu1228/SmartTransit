#include "TransitApplication.h"
#include <SmartTransit/Types/SimulationClock.h>

#include <algorithm>
#include <set>

namespace smarttransit {

Response<TripBatch> TransitApplication::generateTrips(ServicePlanId id, int serviceDay) const
{
    if (!isAdmin()) return denied<TripBatch>();
    if (!data_.servicePlans.contains(id)) return fail<TripBatch>("运营计划不存在", StatusCode::NotFound);
    const auto plan = *editServicePlan(id).data;
    if (serviceDay < 1 || (serviceDay - 1) % 7 + 1 != plan.weekday) {
        return fail<TripBatch>("运营日与计划星期不符");
    }

    // 跨午夜的班次也要按同一条时间轴查重。
    std::set<std::int64_t> booked;
    const auto& departures = data_.operations.departures;
    for (auto key : departures.keys()) {
        const auto& row = *departures.find(key);
        if (row.patternId == plan.patternId) {
            booked.insert(SimulationClock::at(row.trip.serviceDay, row.trip.departureSeconds));
        }
    }
    TripBatch result{data_.version, id, serviceDay, {}};
    for (const auto& period : plan.periods) {
        for (std::int64_t t = period.startSeconds; t < period.endSeconds; t += period.headwaySeconds) {
            const int seconds = static_cast<int>(t);
            if (booked.count(SimulationClock::at(serviceDay, seconds))) continue;
            // 大时段分批取，保存后可继续生成剩余班次。
            if (result.trips.size() == 1000) {
                result.more = true;
                return ok(std::move(result));
            }
            result.trips.push_back({period.id, {}, serviceDay, seconds});
        }
    }
    return ok(std::move(result));
}

Response<std::vector<TripId>> TransitApplication::saveTrips(const TripBatch& batch)
{
    if (!isAdmin()) return denied<std::vector<TripId>>();
    using Ids = std::vector<TripId>;
    if (batch.version != data_.version) return fail<Ids>("排班草稿已过期，请重新生成", StatusCode::Conflict);
    if (batch.trips.empty()) return fail<Ids>("没有需要保存的班次");
    auto draft = data_;
    Ids ids;
    for (const auto& trip : batch.trips) {
        const auto* period = data_.servicePeriods.find(trip.periodId);
        if (!period || period->planId != batch.planId || trip.serviceDay != batch.serviceDay) {
            return fail<Ids>("班次的时段或运营日不属于当前批次");
        }
        if (!data_.vehicles.contains(trip.vehicleId)) return fail<Ids>("请给每个待保存的班次指定已有车辆");
        TripId id{draft.allocateId()};
        ids.push_back(id);
        draft.trips.insert(id, trip);
    }
    const auto error = data_.commit(draft);
    if (!error.empty()) return fail<Ids>(error, StatusCode::Conflict);
    return ok(std::move(ids));
}

Response<TripId> TransitApplication::addTrip(const Trip& trip)
{
    if (!isAdmin()) return denied<TripId>();
    auto* period = data_.servicePeriods.find(trip.periodId);
    if (!period) return fail<TripId>("发车时段不存在", StatusCode::NotFound);
    auto saved = saveTrips({data_.version, period->planId, trip.serviceDay, {trip}});
    if (!saved.ok()) return fail<TripId>(saved.message, saved.code);
    return ok(saved.data->front());
}

Response<TripInfo> TransitApplication::getTrip(TripId id) const
{
    const auto* row = data_.operations.departures.find(id);
    if (!row) return fail<TripInfo>("班次不存在", StatusCode::NotFound);
    return ok(*row);
}

Response<std::vector<TripInfo>> TransitApplication::tripsOnDay(int serviceDay, RoutePatternId pattern) const
{
    if (serviceDay < 1) return fail<std::vector<TripInfo>>("运营日从 1 开始");
    if (pattern.isValid() && !data_.patterns.contains(pattern)) {
        return fail<std::vector<TripInfo>>("运行路径不存在", StatusCode::NotFound);
    }
    std::vector<TripInfo> result;
    const auto& departures = data_.operations.departures;
    for (auto id : departures.keys()) {
        const auto& row = *departures.find(id);
        if (row.trip.serviceDay != serviceDay) continue;
        if (!pattern.isValid() || pattern == row.patternId) result.push_back(row);
    }
    std::sort(result.begin(), result.end(), [](const TripInfo& x, const TripInfo& y) {
        if (x.trip.departureSeconds != y.trip.departureSeconds) {
            return x.trip.departureSeconds < y.trip.departureSeconds;
        }
        return x.id < y.id;
    });
    return ok(std::move(result));
}

Response<bool> TransitApplication::updateTrip(TripId id, const Trip& trip)
{
    if (!isAdmin()) return denied<bool>();
    const auto* old = data_.operations.departures.find(id);
    if (!old) return fail<bool>("班次不存在", StatusCode::NotFound);
    if (old->record) return fail<bool>("已有运行记录的班次不能直接改排", StatusCode::Conflict);
    auto draft = data_;
    draft.trips.update(id, trip);
    const auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>(error, StatusCode::Conflict);
    return ok(true);
}

Response<bool> TransitApplication::removeTrip(TripId id)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.trips.erase(id)) return fail<bool>("班次不存在", StatusCode::NotFound);
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>("班次仍有关联运行记录，" + error, StatusCode::Conflict);
    return ok(true);
}

Response<RouteProfile> TransitApplication::routeProfile(RoutePatternId id) const
{
    const auto* timeline = data_.operations.timelines.find(id);
    if (!timeline) return fail<RouteProfile>("运行路径不存在", StatusCode::NotFound);
    RouteProfile result{id, {}};
    result.points.reserve(timeline->points.size());
    for (const auto& item : timeline->points) result.points.push_back(item.point);
    return ok(std::move(result));
}

Response<TripPosition> TransitApplication::tripPosition(TripId id, std::int64_t nowSeconds) const
{
    if (nowSeconds < 0) return fail<TripPosition>("模拟时刻不能早于第 1 天零点");
    auto* trip = data_.operations.departures.find(id);
    if (!trip) return fail<TripPosition>("班次不存在", StatusCode::NotFound);
    auto* timeline = data_.operations.timelines.find(trip->patternId);
    return ok(timeline->locate(*trip, nowSeconds));
}

} // namespace smarttransit
