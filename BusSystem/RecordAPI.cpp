#include "API.h"

using namespace std;

// 记录编号不会因删除而改变，不能直接把 recordId 当成顺序表下标。
int RecordAPI::findIndex(int recordId) const {
    for (int i = 0; i < db.records.size(); ++i) {
        if (db.records[i].recordId == recordId) return i;
    }
    return -1;
}

int RecordAPI::addRecord(const RunRecord& record) {
    if (!db.validRecord(record)) return 0;
    RunRecord row = record;
    row.recordId = db.nextRecordId++;
    db.records.pushBack(row);
    db.autoSave();
    return row.recordId;
}

const RunRecord* RecordAPI::getRecord(int recordId) const {
    int i = findIndex(recordId);
    return i < 0 ? nullptr : &db.records[i];
}

bool RecordAPI::updateRecord(const RunRecord& record) {
    int i = findIndex(record.recordId);
    if (i < 0 || !db.validRecord(record)) return false;
    db.records[i] = record;
    db.autoSave();
    return true;
}

bool RecordAPI::deleteRecord(int recordId) {
    if (!db.records.erase(findIndex(recordId))) return false;
    db.autoSave();
    return true;
}

// 归并时相同关键字先取左半段，保持原来的相对顺序。
static bool leftFirst(const RunRecord& a, const RunRecord& b, RecordOrder order) {
    if (order == RecordOrder::Passengers) return a.passengerCount >= b.passengerCount;
    if (order == RecordOrder::Delay) return a.delay() >= b.delay();
    if (a.date != b.date) return a.date < b.date;
    return a.actualTime <= b.actualTime;
}

static void mergeSort(vector<RunRecord>& rows, vector<RunRecord>& temp,
                      int left, int right, RecordOrder order) {
    // 左闭右开区间 [left, right)，只剩一条记录时自然有序。
    if (right - left <= 1) return;
    int mid = (left + right) / 2;
    mergeSort(rows, temp, left, mid, order);
    mergeSort(rows, temp, mid, right, order);

    int i = left, j = mid, k = left;
    while (i < mid && j < right) {
        if (leftFirst(rows[i], rows[j], order)) temp[k++] = rows[i++];
        else temp[k++] = rows[j++];
    }
    while (i < mid) temp[k++] = rows[i++];
    while (j < right) temp[k++] = rows[j++];
    for (int p = left; p < right; ++p) rows[p] = temp[p];
}

vector<RunRecord> RecordAPI::listRecords(int lineId, RecordOrder order) const {
    vector<RunRecord> result;
    for (int i = 0; i < db.records.size(); ++i) {
        if (lineId == 0 || db.records[i].lineId == lineId)
            result.push_back(db.records[i]);
    }
    // 只排序查询副本，原表及其主键保持不变。
    if (order != RecordOrder::Original) {
        vector<RunRecord> temp(result.size());
        mergeSort(result, temp, 0, static_cast<int>(result.size()), order);
    }
    return result;
}

// 按实际发车小时汇总客流。跨午夜时从零点重新计时。
vector<int> RecordAPI::hourlyPassengers(int lineId) const {
    vector<int> passengers(24, 0);
    for (const RunRecord& r : listRecords(lineId))
        passengers[r.actualTime / 60 % 24] += r.passengerCount;
    return passengers;
}

int RecordAPI::peakHour(int lineId) const {
    vector<int> passengers = hourlyPassengers(lineId);
    int peak = 0, count = 0;
    for (int h = 0; h < 24; ++h) {
        if (passengers[h] > 0) ++count;
        if (passengers[h] > passengers[peak]) peak = h;
    }
    return count >= 2 ? peak : -1;
}
