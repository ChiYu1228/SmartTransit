#include "TransitApplication.h"

#include <algorithm>

namespace smarttransit {

Response<RunRecordId> TransitApplication::saveRunRecord(const RunRecord& record)
{
    if (!isAdmin()) return denied<RunRecordId>();
    const auto* trip = data_.operations.departures.find(record.tripId);
    if (!trip) return fail<RunRecordId>("班次不存在", StatusCode::NotFound);
    if (record.boardings < 0 || (record.cancelled && record.boardings != 0)) {
        return fail<RunRecordId>("客流量不能为负，取消班次的上车人次必须为零");
    }

    auto draft = data_;
    RunRecordId id;
    if (trip->record) {
        id = trip->record->id;
        draft.runRecords.update(id, record);
    } else {
        id = RunRecordId{draft.allocateId()};
        draft.runRecords.insert(id, record);
    }
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<RunRecordId>(error, StatusCode::Conflict);
    return ok(id);
}

Response<RunRecordInfo> TransitApplication::getRunRecord(RunRecordId id) const
{
    auto* row = data_.runRecords.find(id);
    if (!row) return fail<RunRecordInfo>("运行记录不存在", StatusCode::NotFound);
    return ok(RunRecordInfo{id, *row});
}

Response<bool> TransitApplication::removeRunRecord(RunRecordId id)
{
    if (!isAdmin()) return denied<bool>();
    auto draft = data_;
    if (!draft.runRecords.erase(id)) return fail<bool>("运行记录不存在", StatusCode::NotFound);
    // 删掉延误或取消记录后，班次恢复按计划运行，要重新检查车辆占用。
    auto error = data_.commit(draft);
    if (!error.empty()) return fail<bool>(error, StatusCode::Conflict);
    return ok(true);
}

Response<std::vector<RunRecordInfo>> TransitApplication::runRecords(int day, LineId line,
                                                                   RecordOrder order) const
{
    using Rows = std::vector<RunRecordInfo>;
    if (line.isValid() && !data_.lines.contains(line)) return fail<Rows>("线路不存在", StatusCode::NotFound);
    auto trips = tripsOnDay(day, {});
    if (!trips.ok()) return fail<Rows>(trips.message, trips.code);
    Rows rows;
    for (const auto& trip : *trips.data) {
        if (line.isValid() && trip.lineId != line) continue;
        if (trip.record) rows.push_back(*trip.record);
    }
    if (order == RecordOrder::Delay || order == RecordOrder::Boardings) {
        // 相同客流或延误时，保留原有的计划发车次序。
        std::stable_sort(rows.begin(), rows.end(), [order](const RunRecordInfo& a, const RunRecordInfo& b) {
            if (order == RecordOrder::Delay) return a.record.delaySeconds > b.record.delaySeconds;
            return a.record.boardings > b.record.boardings;
        });
    }
    return ok(std::move(rows));
}

Response<OperationStats> TransitApplication::operationStats(int day, LineId line) const
{
    if (day < 1) return fail<OperationStats>("运营日从 1 开始");
    if (line.isValid() && !data_.lines.contains(line)) {
        return fail<OperationStats>("线路不存在", StatusCode::NotFound);
    }
    OperationStats stats;
    const auto& departures = data_.operations.departures;
    for (auto id : departures.keys()) {
        const auto& row = *departures.find(id);
        if (row.trip.serviceDay != day || (line.isValid() && line != row.lineId)) continue;
        ++stats.trips;
        if (!row.record) continue;
        ++stats.recorded;
        const auto& record = row.record->record;
        if (record.cancelled) {
            ++stats.cancelled;
            continue;
        }
        if (record.delaySeconds > 0) ++stats.delayed;
        stats.boardings += record.boardings;
    }
    return ok(stats);
}

} // namespace smarttransit
