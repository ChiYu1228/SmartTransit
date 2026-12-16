#pragma once

#include <SmartTransit/DTO/Network.h>

#include <string>

namespace smarttransit {

// 同名站点用 StationId 区分。站名只在这里维护。
struct Station {
    std::string name;
    bool underMaintenance = false;  // 整站停用，保留下属站台各自的维护状态
};

struct StationNode {
    StationId stationId;
    NodeKind kind = NodeKind::Platform;
    std::string name;
    bool underMaintenance = false;  // 节点自己的状态，不改变车辆行驶路径
};

} // namespace smarttransit
