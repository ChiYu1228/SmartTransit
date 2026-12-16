#include "TransitApplication.h"
#include "Domain/Routing/JourneyPlanner.h"

namespace smarttransit {

Response<std::vector<Journey>> TransitApplication::planJourney(const JourneyQuery& query) const
{
    using Plans = std::vector<Journey>;
    if (!data_.stations.contains(query.from) || !data_.stations.contains(query.to)) {
        return fail<Plans>("起点站或终点站不存在", StatusCode::NotFound);
    }
    if (query.departure && *query.departure < 0) return fail<Plans>("出发时刻不能早于第 1 天零点");
    if (query.preference < RoutePreference::Recommended || query.preference > RoutePreference::LessWalking) {
        return fail<Plans>("出行偏好无效");
    }

    // 指定入口等具体节点时，先核对所属站点。开放状态交给搜索过程判断。
    auto belongsTo = [this](StationNodeId id, StationId station) {
        const auto* node = data_.stationNodes.find(id);
        return node && node->stationId == station;
    };
    if (query.fromNode.isValid() && !belongsTo(query.fromNode, query.from)) {
        return fail<Plans>("指定的出发节点不属于起点站");
    }
    if (query.toNode.isValid() && !belongsTo(query.toNode, query.to)) {
        return fail<Plans>("指定的到达节点不属于终点站");
    }

    JourneyPlanner planner(data_, query);
    return ok(planner.search());
}

} // namespace smarttransit
