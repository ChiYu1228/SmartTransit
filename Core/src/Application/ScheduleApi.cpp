#include "TransitApplication.h"

#include <algorithm>

namespace smarttransit {

Response<VehicleId> TransitApplication::addVehicle(const std::string& fleetNumber, int capacity)
{
    if (!isAdmin()) return denied<VehicleId>();
    auto draft = data_;
    VehicleId id{draft.allocateId()};
    draft.vehicles.insert(id, {fleetNumber, capacity});
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<VehicleId>(error);
    return ok(id);
}

Response<VehicleInfo> TransitApplication::getVehicle(VehicleId id) const
{
    auto* v = data_.vehicles.find(id);
    if (!v) return fail<VehicleInfo>("车辆不存在", StatusCode::NotFound);
    return ok(VehicleInfo{id, v->fleetNumber, v->capacity});
}

Response<std::vector<VehicleInfo>> TransitApplication::searchVehicles(const std::string& keyword) const
{
    std::vector<VehicleInfo> result;
    auto ids = data_.vehicles.keys();
    std::sort(ids.begin(), ids.end());
    for (auto id : ids) {
        const auto& v = *data_.vehicles.find(id);
        if (v.fleetNumber.find(keyword) != std::string::npos) {
            result.push_back({id, v.fleetNumber, v.capacity});
        }
    }
    return ok(std::move(result));
}

Response<bool> TransitApplication::updateVehicle(VehicleId id, const std::string& fleetNumber, int capacity)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.vehicles.update(id, {fleetNumber, capacity})) return fail<bool>("车辆不存在", StatusCode::NotFound);
    return done(data_.commit(draft));
}

Response<bool> TransitApplication::removeVehicle(VehicleId id)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.vehicles.erase(id)) return fail<bool>("车辆不存在", StatusCode::NotFound);
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>("车辆仍有关联班次，" + error, StatusCode::Conflict);
    return ok(true);
}

Response<ServicePlanDraft> TransitApplication::editServicePlan(ServicePlanId id) const
{
    ServicePlanDraft form;
    form.version = data_.version;
    if (!id.isValid()) return ok(form);
    const auto* plan = data_.servicePlans.find(id);
    if (!plan) return fail<ServicePlanDraft>("运营计划不存在", StatusCode::NotFound);
    form.id = id;
    form.patternId = plan->patternId;
    form.weekday = plan->weekday;
    for (auto key : data_.servicePeriods.keys()) {
        const auto& period = *data_.servicePeriods.find(key);
        if (period.planId == id) {
            form.periods.push_back({period.startSeconds, period.endSeconds, period.headwaySeconds, key});
        }
    }
    std::sort(form.periods.begin(), form.periods.end(), [](const PeriodDraft& x, const PeriodDraft& y) {
        return x.startSeconds < y.startSeconds;
    });
    return ok(std::move(form));
}

Response<std::vector<ServicePlanDraft>> TransitApplication::servicePlans(RoutePatternId pattern) const
{
    if (pattern.isValid() && !data_.patterns.contains(pattern)) {
        return fail<std::vector<ServicePlanDraft>>("运行路径不存在", StatusCode::NotFound);
    }
    std::vector<ServicePlanDraft> plans;
    for (auto id : data_.servicePlans.keys()) {
        if (!pattern.isValid() || data_.servicePlans.find(id)->patternId == pattern) {
            plans.push_back(*editServicePlan(id).data);
        }
    }
    std::sort(plans.begin(), plans.end(), [](const ServicePlanDraft& x, const ServicePlanDraft& y) {
        if (x.patternId != y.patternId) return x.patternId < y.patternId;
        return x.weekday < y.weekday;
    });
    return ok(std::move(plans));
}

static void erasePeriods(TransitTables& draft, ServicePlanId id)
{
    for (auto key : draft.servicePeriods.keys()) {
        if (draft.servicePeriods.find(key)->planId == id) draft.servicePeriods.erase(key);
    }
}

Response<ServicePlanDraft> TransitApplication::saveServicePlan(const ServicePlanDraft& form)
{
    if (!isAdmin()) return denied<ServicePlanDraft>();
    if (form.version != data_.version) return fail<ServicePlanDraft>("运营计划草稿已过期", StatusCode::Conflict);
    if (form.periods.empty()) return fail<ServicePlanDraft>("至少设置一个发车时段");

    auto draft = data_;
    auto id = form.id;
    if (id.isValid()) {
        const auto* old = data_.servicePlans.find(id);
        if (!old) return fail<ServicePlanDraft>("运营计划不存在", StatusCode::NotFound);
        if (old->patternId != form.patternId || old->weekday != form.weekday) {
            for (auto key : data_.trips.keys()) {
                auto period = data_.trips.find(key)->periodId;
                if (data_.servicePeriods.find(period)->planId == id) {
                    return fail<ServicePlanDraft>("已有班次的运营计划不能更换方向或星期", StatusCode::Conflict);
                }
            }
        }
        erasePeriods(draft, id);
        draft.servicePlans.update(id, {form.patternId, form.weekday});
    } else {
        id = ServicePlanId{draft.allocateId()};
        draft.servicePlans.insert(id, {form.patternId, form.weekday});
    }

    for (const auto& period : form.periods) {
        auto key = period.id;
        if (key.isValid()) {
            const auto* old = data_.servicePeriods.find(key);
            if (!old || old->planId != id) return fail<ServicePlanDraft>("时段不属于当前运营计划");
        } else {
            key = ServicePeriodId{draft.allocateId()};
        }
        ServicePeriod row{id, period.startSeconds, period.endSeconds, period.headwaySeconds};
        if (!draft.servicePeriods.insert(key, row)) return fail<ServicePlanDraft>("发车时段编号重复");
    }
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<ServicePlanDraft>(error);
    return editServicePlan(id);
}

Response<bool> TransitApplication::removeServicePlan(ServicePlanId id, std::uint64_t expectedVersion)
{
    if (!isAdmin()) return denied<bool>();
    if (expectedVersion != data_.version) return fail<bool>("请先刷新运营计划", StatusCode::Conflict);
    auto draft = data_;
    if (!draft.servicePlans.erase(id)) return fail<bool>("运营计划不存在", StatusCode::NotFound);
    erasePeriods(draft, id);
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>("运营计划仍有关联班次，" + error, StatusCode::Conflict);
    return ok(true);
}

} // namespace smarttransit
