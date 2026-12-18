#include "API.h"
#include <algorithm>

using namespace std;

// 前缀和表示从首站出发后，第几分钟到达各站。
vector<int> LineAPI::arrivalMinutes(const SeqList<LineStop>& stops) {
    vector<int> arrival(stops.size(), 0);
    for (int i = 1; i < stops.size(); ++i)
        arrival[i] = arrival[i - 1] + stops[i].travelTime;
    return arrival;
}

// 二分定位区间起点。恰好到站时进入下一区间，终点归入最后一段。
int LineAPI::sectionAt(const vector<int>& arrival, double minutes) {
    if (arrival.size() < 2) return -1;
    int left = 0, right = static_cast<int>(arrival.size()) - 1;
    while (left + 1 < right) {
        int mid = (left + right) / 2;
        if (arrival[mid] <= minutes) left = mid;
        else right = mid;
    }
    return left;
}

// 站点首末班到站时刻 = 起点发车时刻 + 到本站的累计时间。
int Line::nextArrival(int offset, int now) const {
    if (!isOpen || interval <= 0) return -1;
    int first = firstTime + offset, last = lastTime + offset;
    if (now <= last - 1440) {  // 凌晨还可能有前一天发出的夜班车
        first -= 1440;
        last -= 1440;
    }
    if (now <= first) return first;
    if (now > last) return first + 1440;
    int k = (now - first + interval - 1) / interval;  // 向上取整
    return min(first + k * interval, last);          // 末班车按公布时刻发出
}

bool Line::isLoop(int direction) const {
    if (direction < 0 || direction > 1) return false;
    const auto& s = stops[direction];
    return s.size() >= 3 && s[0].stationId == s[s.size() - 1].stationId;
}

bool Line::passesStation(int stationId) const {
    for (const auto& s : stops) {
        for (int i = 0; i < s.size(); ++i) {
            if (s[i].stationId == stationId) return true;
        }
    }
    return false;
}

bool Line::hasTwoStations(int direction, int skipStationId) const {
    if (direction < 0 || direction > 1) return false;
    const auto& s = stops[direction];
    int firstId = 0;
    for (int i = 0; i < s.size(); ++i) {
        int id = s[i].stationId;
        if (id == skipStationId) continue;
        if (firstId == 0) firstId = id;
        else if (id != firstId) return true;
    }
    return false;
}

int LineAPI::addLine(const Line& line) {
    if (!db.validLine(line)) return 0;
    int id = db.nextLineId;
    if (!db.lines.insert(id, line)) return 0;
    ++db.nextLineId;
    db.autoSave();
    return id;
}

const Line* LineAPI::getLine(int lineId) const {
    return db.lines.find(lineId);
}

vector<int> LineAPI::searchLines(const string& keyword) const {
    vector<int> result;
    for (int id : db.lines.keys()) {
        if (getLine(id)->lineNumber.find(keyword) != string::npos)
            result.push_back(id);
    }
    sort(result.begin(), result.end());
    return result;
}

vector<int> LineAPI::linesAt(int stationId) const {
    vector<int> result;
    for (int id : db.lines.keys()) {
        // 每条线路最多加入一次，即使正反两个方向都经过该站。
        if (getLine(id)->passesStation(stationId))
            result.push_back(id);
    }
    sort(result.begin(), result.end());
    return result;
}

bool LineAPI::updateLine(int lineId, const Line& line) {
    if (!db.validLine(line, lineId)) return false;
    if (!db.lines.update(lineId, line)) return false;
    db.autoSave();
    return true;
}

bool LineAPI::setLineOpen(int lineId, bool isOpen) {
    const Line* original = getLine(lineId);
    if (!original) return false;
    Line line = *original;
    line.isOpen = isOpen;
    return updateLine(lineId, line);
}

bool LineAPI::deleteLine(int lineId) {
    // 已有运行记录的线路可以停运，保留编号供历史记录查询。
    for (int i = 0; i < db.records.size(); ++i) {
        if (db.records[i].lineId == lineId) return false;
    }
    if (!db.lines.erase(lineId)) return false;
    db.autoSave();
    return true;
}

SeqList<LineStop> LineAPI::reverseStops(const SeqList<LineStop>& stops) {
    SeqList<LineStop> result;
    if (stops.empty()) return result;

    int last = stops.size() - 1;
    result.pushBack({stops[last].stationId, 0});
    // A(0) → B(3) → C(5) 反向为 C(0) → B(5) → A(3)。
    // 车从 i 到 i-1，取的是正向到达 i 时所需的时间。
    for (int i = last; i > 0; --i)
        result.pushBack({stops[i - 1].stationId, stops[i].travelTime});
    return result;
}

bool LineAPI::insertStop(int lineId, int direction, int index, int stationId,
                         int travelTime, int nextTime) {
    const Line* original = getLine(lineId);
    if (!original || direction < 0 || direction > 1) return false;
    Line line = *original;
    if (!insertStop(line.stops[direction], index, stationId, travelTime, nextTime)) return false;
    return updateLine(lineId, line);
}

bool LineAPI::insertStop(SeqList<LineStop>& stops, int index, int stationId,
                         int travelTime, int nextTime) {
    if (index < 0 || index > stops.size()) return false;
    if (stops.empty()) return stops.insert(0, {stationId, 0});
    if (travelTime <= 0 || nextTime < 0) return false;

    if (index == 0) {
        // 插到最前面时，输入的是新起点到原起点的时间。
        stops[0].travelTime = travelTime;
        stops.insert(0, {stationId, 0});
    } else {
        if (index < stops.size()) {
            // A → C 拆成 A → B → C，默认保持总时间，也可手动指定 B → C。
            if (nextTime == 0) nextTime = stops[index].travelTime - travelTime;
            if (nextTime <= 0) return false;
            stops[index].travelTime = nextTime;
        }
        stops.insert(index, {stationId, travelTime});
    }
    return true;
}

void LineAPI::eraseStop(SeqList<LineStop>& stops, int index, int mergedTime) {
    if (index < 0 || index >= stops.size()) return;
    if (index + 1 < stops.size()) {
        LineStop& next = stops[index + 1];
        if (index == 0) next.travelTime = 0;           // 下一站接任起点
        else if (mergedTime > 0) next.travelTime = mergedTime;
        else next.travelTime += stops[index].travelTime;
    }
    stops.erase(index);  // 删除终点时没有后继，直接删掉即可
}

bool LineAPI::removeStop(int lineId, int direction, int index, int mergedTime) {
    const Line* original = getLine(lineId);
    if (!original || direction < 0 || direction > 1 || mergedTime < 0) return false;
    Line line = *original;
    auto& stops = line.stops[direction];
    if (index < 0 || index >= stops.size()) return false;

    // 按站序删除一次停靠，站点表以及其他线路保持不变。
    eraseStop(stops, index, mergedTime);
    return updateLine(lineId, line);
}
