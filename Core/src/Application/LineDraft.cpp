#include "TransitApplication.h"

#include <algorithm>

namespace smarttransit {
namespace {

bool hasPrevious(const PatternDraft& pattern, std::size_t pos)
{
    const RoutePattern route{{}, pattern.direction};
    return !pattern.stops.empty() && (pos > 0 || route.isLoop());
}

StopDraft& previous(PatternDraft& pattern, std::size_t pos)
{
    return pos == 0 ? pattern.stops.back() : pattern.stops[pos - 1];
}

} // namespace

Response<LineDraft> TransitApplication::insertStop(LineDraft draft, std::size_t path,
                                                   std::size_t pos, StationNodeId node) const
{
    if (!isAdmin()) return denied<LineDraft>();
    if (draft.version != data_.version) return fail<LineDraft>("线路草稿已过期", StatusCode::Conflict);
    if (path >= draft.patterns.size() || pos > draft.patterns[path].stops.size()) {
        return fail<LineDraft>("插入位置无效");
    }
    const auto* platform = data_.stationNodes.find(node);
    if (!platform || platform->kind != NodeKind::Platform) return fail<LineDraft>("请选择已有站台");

    auto& pattern = draft.patterns[path];
    auto& order = pattern.stops;
    StopDraft added{node};
    if (hasPrevious(pattern, pos)) {
        // 快线增停原路上的站台，直接把原路段序列一分为二，保留已经选好的走向。
        auto& roads = previous(pattern, pos).roads;
        std::size_t cut = 0;
        for (std::size_t i = 0; i + 1 < roads.size(); ++i) {
            const auto* road = data_.roadSegments.find(roads[i]);
            if (!road) return fail<LineDraft>("原区间的路段不存在");
            if (road->to == node) {
                if (cut != 0) return fail<LineDraft>("原路多次经过该站台，请明确指定分段位置");
                cut = i + 1;
            }
        }
        if (cut) {
            added.roads.assign(roads.begin() + cut, roads.end());
            roads.resize(cut);
        } else {
            roads.clear();  // 新站不在原区间上，保存时重新匹配两段道路
        }
    }
    order.insert(order.begin() + pos, added);
    return ok(std::move(draft));
}

Response<LineDraft> TransitApplication::eraseStop(LineDraft draft, std::size_t path, std::size_t pos) const
{
    if (!isAdmin()) return denied<LineDraft>();
    if (draft.version != data_.version) return fail<LineDraft>("线路草稿已过期", StatusCode::Conflict);
    if (path >= draft.patterns.size() || pos >= draft.patterns[path].stops.size()) {
        return fail<LineDraft>("停靠位置无效");
    }
    auto& pattern = draft.patterns[path];
    auto& order = pattern.stops;
    if (order.size() > 1 && hasPrevious(pattern, pos)) {
        auto& arriving = previous(pattern, pos).roads;
        const auto& leaving = order[pos].roads;
        if (arriving.empty() || leaving.empty()) arriving.clear();
        else arriving.insert(arriving.end(), leaving.begin(), leaving.end());
    }
    order.erase(order.begin() + pos);
    return ok(std::move(draft));
}

Response<LineDraft> TransitApplication::moveStop(LineDraft draft, std::size_t path,
                                                 std::size_t from, std::size_t to) const
{
    if (!isAdmin()) return denied<LineDraft>();
    if (draft.version != data_.version) return fail<LineDraft>("线路草稿已过期", StatusCode::Conflict);
    if (path >= draft.patterns.size()) return fail<LineDraft>("运行路径不存在");
    auto& pattern = draft.patterns[path];
    auto& order = pattern.stops;
    if (from >= order.size() || to >= order.size()) return fail<LineDraft>("移动位置无效");
    if (from == to) return ok(std::move(draft));

    // 保留停靠编号，只重新匹配相邻关系改变的区间。
    auto moved = order[from];
    moved.roads.clear();
    if (hasPrevious(pattern, from)) previous(pattern, from).roads.clear();
    order.erase(order.begin() + from);
    if (hasPrevious(pattern, to)) previous(pattern, to).roads.clear();
    order.insert(order.begin() + to, moved);
    return ok(std::move(draft));
}

Response<LineDraft> TransitApplication::appendReverse(LineDraft draft, std::size_t path) const
{
    if (!isAdmin()) return denied<LineDraft>();
    if (draft.version != data_.version) return fail<LineDraft>("线路草稿已过期", StatusCode::Conflict);
    if (path >= draft.patterns.size()) return fail<LineDraft>("运行路径不存在");
    auto reverse = draft.patterns[path];
    reverse.id = {};
    switch (reverse.direction) {
    case RouteDirection::Outbound: reverse.direction = RouteDirection::Inbound; break;
    case RouteDirection::Inbound:  reverse.direction = RouteDirection::Outbound; break;
    case RouteDirection::InnerLoop: reverse.direction = RouteDirection::OuterLoop; break;
    case RouteDirection::OuterLoop: reverse.direction = RouteDirection::InnerLoop; break;
    case RouteDirection::Loop: break;
    }
    const RoutePattern route{{}, reverse.direction};
    auto begin = reverse.stops.begin();
    if (route.isLoop() && !reverse.stops.empty()) ++begin;
    std::reverse(begin, reverse.stops.end());
    for (auto& stop : reverse.stops) {
        stop.id = {};
        stop.roads.clear();  // 下行必须有自己的有向道路，不能倒用上行路段
    }
    draft.patterns.push_back(std::move(reverse));
    return ok(std::move(draft));
}

} // namespace smarttransit
