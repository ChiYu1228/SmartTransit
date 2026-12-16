#pragma once

#include <SmartTransit/DTO/Operation.h>

#include <string>

namespace smarttransit {

struct ServicePlan {
    RoutePatternId patternId;
    int weekday = 0;  // 周一为 1，周日为 7
};

// 时间从运营日零点起算，区间左闭右开。次日 01:00 记为 25 * 3600 秒。
struct ServicePeriod {
    ServicePlanId planId;
    int startSeconds = 0;
    int endSeconds = 0;
    int headwaySeconds = 0;
};

struct Vehicle {
    std::string fleetNumber;  // 车辆自编号
    int capacity = 0;
};

} // namespace smarttransit
