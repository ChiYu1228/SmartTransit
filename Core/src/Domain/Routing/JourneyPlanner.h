#pragma once

#include "PassengerNetwork.h"
#include "DataStructure/MinHeap.hpp"
#include "DataStructure/SeqList.hpp"
#include <SmartTransit/DTO/Journey.h>

namespace smarttransit {

// 一条标签表示“怎样到达这个位置”。同一站点可以同时保留多条标签。
struct SearchState {
    StationNodeId nodeId;       // 由节点反查所属站点，换站台必须走通道
    LineStopId continueAt;      // 非零表示能从这次停靠继续坐原车
    TripId tripId;
    std::int64_t time = 0;      // 真实时刻，估算模式下从 0 开始
    std::int64_t walkMeters = 0;
    int boardings = 0;

    // 用前驱下标还原路线。每一步只会填入 walkId 或 fromStop 之一。
    std::optional<std::size_t> previous;
    WalkingEdgeId walkId;
    LineStopId fromStop;
    std::int64_t waitSeconds = 0;
    bool active = true;

    int transfers() const { return boardings == 0 ? 0 : boardings - 1; }
};

class JourneyPlanner {
public:
    JourneyPlanner(const TransitTables& data, const JourneyQuery& query);
    std::vector<Journey> search();

private:
    struct Pending {
        double cost;
        std::size_t index;

        bool operator<(const Pending& other) const
        {
            if (cost != other.cost) return cost < other.cost;
            return index < other.index;
        }
    };

    const TransitTables& data_;
    JourneyQuery query_;
    PassengerNetwork network_;

    SeqList<SearchState> states_;   // 标签只追加，前驱下标在扩容后仍然有效
    MinHeap<Pending> pending_;
    std::map<StationNodeId, std::vector<std::size_t>> labels_;
    std::vector<std::size_t> destinations_;

    double cost(const SearchState& state) const;
    void relax(const SearchState& candidate);
    void expand(std::size_t index);

    JourneyPoint point(StationNodeId node, LineStopId stop = {}) const;
    Journey restore(std::size_t index) const;
    std::vector<Journey> results() const;
};

} // namespace smarttransit
