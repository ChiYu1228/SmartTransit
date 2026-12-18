#include "Database.h"
#include <fstream>
#include <iomanip>
#include <sstream>

using namespace std;

static size_t hashId(const int& id) {
    return static_cast<size_t>(id);
}

static size_t hashUsername(const string& name) {
    size_t value = 0;
    for (unsigned char ch : name)
        value = value * 131 + ch;
    return value;
}

Database::Database() : stations(hashId), lines(hashId), users(hashUsername) {}

// 新增、修改、从文件恢复共用同一组表间约束。
bool Database::validLine(const Line& line, int currentId) const {
    if (line.lineNumber.empty() || line.fare < 0 || line.interval < 0) return false;
    if (line.firstTime < 0 || line.lastTime < line.firstTime) return false;
    if (line.stops[0].empty() && line.stops[1].empty()) return false;

    for (int id : lines.keys()) {
        if (id != currentId && lines.find(id)->lineNumber == line.lineNumber)
            return false;
    }
    for (int d = 0; d < 2; ++d) {
        const auto& stops = line.stops[d];
        if (stops.empty()) continue;
        if (!line.hasTwoStations(d) || stops[0].travelTime != 0) return false;
        for (int i = 0; i < stops.size(); ++i) {
            if (!stations.find(stops[i].stationId)) return false;
            if (i > 0 && stops[i].travelTime <= 0) return false;
        }
    }
    // 修改线路时，运行记录引用的方向必须仍然存在。
    for (int i = 0; i < records.size(); ++i) {
        const RunRecord& r = records[i];
        if (r.lineId == currentId && line.stops[r.direction].empty()) return false;
    }
    return true;
}

bool Database::validRecord(const RunRecord& r) const {
    const Line* line = lines.find(r.lineId);
    if (!line || r.direction < 0 || r.direction > 1) return false;
    return !line->stops[r.direction].empty() && r.date > 0 &&
           r.scheduledTime >= 0 && r.actualTime >= 0 && r.passengerCount >= 0;
}

bool Database::save(const string& filename) const {
    ofstream out(filename);
    if (!out) return false;

    // 每张表先写行数，再逐行写字段。quoted 保留名字里的空格和引号。
    out << nextStationId << ' ' << nextLineId << ' ' << nextRecordId << '\n';
    out << stations.size() << '\n';
    for (int id : stations.keys()) {
        const Station& s = *stations.find(id);
        out << id << ' ' << quoted(s.name) << ' ' << s.isOpen << '\n';
    }

    // 每条线路后面直接跟两个方向的停靠表，读取时自然保留站序。
    out << lines.size() << '\n';
    for (int id : lines.keys()) {
        const Line& line = *lines.find(id);
        out << id << ' ' << quoted(line.lineNumber) << ' ' << line.firstTime << ' '
            << line.lastTime << ' ' << line.fare << ' ' << line.isOpen << ' ' << line.interval << '\n';
        for (const auto& stops : line.stops) {
            out << stops.size() << '\n';
            for (int i = 0; i < stops.size(); ++i)
                out << stops[i].stationId << ' ' << stops[i].travelTime << '\n';
        }
    }

    out << records.size() << '\n';
    for (int i = 0; i < records.size(); ++i) {
        const RunRecord& r = records[i];
        out << r.recordId << ' ' << r.lineId << ' ' << r.direction << ' ' << r.date
            << ' ' << r.scheduledTime << ' ' << r.actualTime << ' ' << r.passengerCount << '\n';
    }

    out << users.size() << '\n';
    for (const string& name : users.keys()) {
        const User& user = *users.find(name);
        out << quoted(name) << ' ' << quoted(user.passwordHash) << ' ' << user.role << '\n';
    }
    out.close();
    return out.good();
}

bool Database::load(const string& filename) {
    ifstream in(filename);
    if (!in) return false;

    // 先读到临时数据库。文件缺行或引用不存在的站点时，原数据保持不变。
    Database temp;
    if (!(in >> temp.nextStationId >> temp.nextLineId >> temp.nextRecordId)) return false;
    if (temp.nextStationId < 1 || temp.nextLineId < 1 || temp.nextRecordId < 1) return false;

    int count, id;
    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        Station s;
        if (!(in >> id >> quoted(s.name) >> s.isOpen)) return false;
        if (id < 1 || id >= temp.nextStationId || s.name.empty()) return false;
        if (!temp.stations.insert(id, s)) return false;
    }

    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        Line line;
        if (!(in >> id >> quoted(line.lineNumber) >> line.firstTime
                 >> line.lastTime >> line.fare >> line.isOpen)) return false;
        // 班距是线路行末的可选字段。未设置时只展示首末班时间。
        string extra;
        getline(in, extra);
        istringstream value(extra);
        value >> ws;
        if (!value.eof() && !(value >> line.interval)) return false;
        if (id < 1 || id >= temp.nextLineId) return false;
        for (auto& stops : line.stops) {
            int n;
            if (!(in >> n) || n < 0) return false;
            for (int j = 0; j < n; ++j) {
                LineStop stop;
                if (!(in >> stop.stationId >> stop.travelTime)) return false;
                stops.pushBack(stop);
            }
        }
        if (!temp.validLine(line) || !temp.lines.insert(id, line)) return false;
    }

    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        RunRecord r;
        if (!(in >> r.recordId >> r.lineId >> r.direction >> r.date
                 >> r.scheduledTime >> r.actualTime >> r.passengerCount)) return false;
        if (r.recordId < 1 || r.recordId >= temp.nextRecordId || !temp.validRecord(r))
            return false;
        for (int j = 0; j < temp.records.size(); ++j) {
            if (temp.records[j].recordId == r.recordId) return false;
        }
        temp.records.pushBack(r);
    }

    if (!(in >> count) || count < 0) return false;
    for (int i = 0; i < count; ++i) {
        string name;
        User user;
        if (!(in >> quoted(name) >> quoted(user.passwordHash) >> user.role)) return false;
        if (name.empty() || !user.valid() || !temp.users.insert(name, user)) return false;
    }
    in >> ws;
    if (!in.eof()) return false;
    in.close();

    *this = temp;
    return true;
}
