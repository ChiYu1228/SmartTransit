#include "TransitApplication.h"
#include "Domain/Line/LineService.h"

#include <algorithm>

namespace smarttransit {

Response<LineDraft> TransitApplication::editLine(LineId id) const
{
    if (!isAdmin()) return denied<LineDraft>();
    if (id.isValid() && !data_.lines.contains(id)) return fail<LineDraft>("线路不存在", StatusCode::NotFound);
    return ok(LineService(data_).edit(id));
}

Response<LineInfo> TransitApplication::previewLine(const LineDraft& draft) const
{
    if (!isAdmin()) return denied<LineInfo>();
    auto copy = data_;
    auto prepared = LineService(data_).prepare(draft, copy);
    if (!prepared.ok()) return fail<LineInfo>(prepared.message, prepared.code);
    auto error = copy.validate();
    if (!error.empty()) return fail<LineInfo>(error);
    return ok(LineService(copy).describe(*prepared.data));
}

Response<LineInfo> TransitApplication::saveLine(const LineDraft& draft)
{
    if (!isAdmin()) return denied<LineInfo>();
    auto copy = data_;
    auto prepared = LineService(data_).prepare(draft, copy);
    if (!prepared.ok()) return fail<LineInfo>(prepared.message, prepared.code);
    auto error = data_.commit(copy);
    if (!error.empty()) return fail<LineInfo>(error);
    return getLine(*prepared.data);
}

Response<LineInfo> TransitApplication::getLine(LineId id) const
{
    if (!data_.lines.contains(id)) return fail<LineInfo>("线路不存在", StatusCode::NotFound);
    return ok(LineService(data_).describe(id));
}

std::vector<LineSummary> TransitApplication::summaries(const std::vector<LineId>& ids) const
{
    std::vector<LineSummary> result;
    for (auto id : ids) {
        const auto& line = *data_.lines.find(id);
        result.push_back({id, line.number, line.fareCents});
    }
    return result;
}

Response<std::vector<LineSummary>> TransitApplication::searchLines(const std::string& keyword) const
{
    std::vector<LineId> ids;
    for (auto id : data_.lines.keys()) {
        if (data_.lines.find(id)->number.find(keyword) != std::string::npos) ids.push_back(id);
    }
    std::sort(ids.begin(), ids.end());
    return ok(summaries(ids));
}

Response<std::vector<LineSummary>> TransitApplication::linesAt(StationId id, bool openStopsOnly) const
{
    if (!data_.stations.contains(id)) return fail<std::vector<LineSummary>>("站点不存在", StatusCode::NotFound);
    return ok(summaries(stations_.linesAt(id, openStopsOnly)));
}

Response<bool> TransitApplication::removeLine(LineId id, std::uint64_t expectedVersion)
{
    if (!isAdmin()) return denied<bool>();
    if (expectedVersion != data_.version) return fail<bool>("数据已变化，请重新读取线路", StatusCode::Conflict);
    if (!data_.lines.contains(id)) return fail<bool>("线路不存在", StatusCode::NotFound);
    auto draft = data_;
    LineService::erase(draft, id);
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>("线路仍被引用，" + error, StatusCode::Conflict);
    return ok(true);
}

} // namespace smarttransit
