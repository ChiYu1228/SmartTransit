#pragma once

#include "structures/HashTable.hpp"
#include "structures/SeqList.hpp"
#include <string>

// 站点表的主键存放在哈希表中，同名站点靠不同的 stationId 区分。
struct Station {
    std::string name;
    bool isOpen = true;  // 关闭时车辆可以通过，乘客不能上下车
};

// 线路停靠表。所属线路、方向和站序分别由外层主键、数组下标和顺序表下标确定。
struct LineStop {
    int stationId;
    int travelTime;      // 从上一站到本站的分钟数，首站为 0
};

struct Line {
    std::string lineNumber;
    int firstTime = 0;   // 从当天 00:00 起算的分钟数
    int lastTime = 0;    // 跨过午夜时允许超过 1440
    int fare = 0;        // 每次上车的票价，单位为分
    bool isOpen = true;
    SeqList<LineStop> stops[2];  // 0 为正向，1 为反向，单向线路可留空一个方向
    int interval = 0;     // 首站发车间隔（分钟），0 表示没有设置班距

    bool isLoop(int direction) const;
    bool passesStation(int stationId) const;
    bool hasTwoStations(int direction, int skipStationId = 0) const;
    int nextArrival(int offset, int now) const;
};

struct RunRecord {
    int recordId = 0;
    int lineId = 0;
    int direction = 0;
    int date = 0;           // 例如 20261218
    int scheduledTime = 0;
    int actualTime = 0;
    int passengerCount = 0;

    int delay() const { return actualTime - scheduledTime; }
};

struct User {
    std::string passwordHash;
    int role = 0;           // 0 为乘客，1 为管理员

    bool valid() const { return !passwordHash.empty() && (role == 0 || role == 1); }
};

class Database {
public:
    HashTable<int, Station> stations;
    HashTable<int, Line> lines;
    SeqList<RunRecord> records;
    HashTable<std::string, User> users;

    // 删除记录后不回收编号，保存文件时三个计数器也要一起写入。
    int nextStationId = 1;
    int nextLineId = 1;
    int nextRecordId = 1;

    Database();
    bool validLine(const Line& line, int currentId = 0) const;
    bool validRecord(const RunRecord& record) const;

    bool save(const std::string& filename = "bus.txt") const;
    bool load(const std::string& filename = "bus.txt");

    // API 返回值表示内存操作结果。写盘失败时可以直接重试保存，避免重复新增。
    bool saveFailed = false;
    void autoSave() { saveFailed = !save(); }
};
