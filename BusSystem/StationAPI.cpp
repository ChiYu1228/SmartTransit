#include "API.h"
#include <algorithm>

using namespace std;

int StationAPI::addStation(const string& name) {
    if (name.empty()) return 0;

    int id = db.nextStationId;
    if (!db.stations.insert(id, {name, true})) return 0;
    ++db.nextStationId;
    db.autoSave();
    return id;
}

const Station* StationAPI::getStation(int stationId) const {
    return db.stations.find(stationId);
}

vector<int> StationAPI::searchStations(const string& keyword) const {
    vector<int> result;
    for (int id : db.stations.keys()) {
        const Station* station = getStation(id);
        if (station->name.find(keyword) != string::npos)
            result.push_back(id);
    }
    sort(result.begin(), result.end());
    return result;
}

bool StationAPI::renameStation(int stationId, const string& name) {
    const Station* station = getStation(stationId);
    if (!station || name.empty()) return false;

    // 线路中存的是站点编号，改名只需更新站点表中的这一行。
    db.stations.update(stationId, {name, station->isOpen});
    db.autoSave();
    return true;
}

bool StationAPI::setStationOpen(int stationId, bool isOpen) {
    const Station* station = getStation(stationId);
    if (!station) return false;

    db.stations.update(stationId, {station->name, isOpen});
    db.autoSave();
    return true;
}

bool StationAPI::deleteStation(int stationId) {
    if (!getStation(stationId)) return false;

    // 第一遍只检查。任何一个方向删完后不足两个不同的站，全表保持原样。
    LineAPI lines(db);
    vector<int> affected = lines.linesAt(stationId);
    for (int id : affected) {
        const Line& line = *lines.getLine(id);
        for (int d = 0; d < 2; ++d) {
            if (!line.stops[d].empty() && !line.hasTwoStations(d, stationId))
                return false;
        }
    }

    // 第二遍才修改。环线首尾可能是同一站，一条线路中也可能多次经过它。
    for (int id : affected) {
        Line line = *lines.getLine(id);
        for (auto& stops : line.stops) {
            int i = 0;
            while (i < stops.size()) {
                if (stops[i].stationId == stationId)
                    LineAPI::eraseStop(stops, i);  // 后一项已左移，继续检查当前位置
                else
                    ++i;
            }
        }
        db.lines.update(id, line);
    }

    db.stations.erase(stationId);
    db.autoSave();  // 多条线路和站点共同构成一次删除，只保存一次
    return true;
}
