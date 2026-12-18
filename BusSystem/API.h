#pragma once

#include "Database.h"
#include <vector>

// 每个 API 都引用 main 中同一个 Database，修改后其他 API 立即能查到。
class StationAPI {
private:
    Database& db;

public:
    explicit StationAPI(Database& database) : db(database) {}

    int addStation(const std::string& name);
    const Station* getStation(int stationId) const;
    std::vector<int> searchStations(const std::string& keyword = "") const;
    bool renameStation(int stationId, const std::string& name);
    bool setStationOpen(int stationId, bool isOpen);
    bool deleteStation(int stationId);
};

enum class Strategy { Recommended, MinStops, MinTime, MinTransfers, MinFare };

// 从上车到下车算一段乘车。中途换乘会产生新的一段。
struct RideSegment {
    int lineId;
    int direction;
    int from;
    int to;
    int stopCount = 0;
    int travelTime = 0;
};

struct Route {
    int cost = -1;  // 按查询策略计算，-1 表示不可达，起终点相同时为 0
    int stopCount = 0;
    int travelTime = 0;
    int transfers = 0;
    int fare = 0;
    std::vector<int> stationIds;          // 完整经过顺序，包括通过但不停靠的站
    std::vector<RideSegment> segments;    // 乘客看到的分段乘车方案
};

struct Edge;
struct Graph;

class LineAPI {
private:
    Database& db;

    bool isSameRide(const Edge& prev, const Edge& next) const;
    int getWeight(const Edge& prev, const Edge& next, Strategy strategy) const;
    int dijkstra(const Graph& graph, int start, int target, Strategy strategy,
                 std::vector<int>& path) const;
    std::vector<bool> reachable(const Graph& graph, int start, int skipLine) const;
    void mergePath(const Graph& graph, int start, const std::vector<int>& path,
                   Route& route) const;

public:
    explicit LineAPI(Database& database) : db(database) {}

    int addLine(const Line& line);
    const Line* getLine(int lineId) const;
    std::vector<int> searchLines(const std::string& keyword = "") const;
    std::vector<int> linesAt(int stationId) const;
    bool updateLine(int lineId, const Line& line);
    bool setLineOpen(int lineId, bool isOpen);
    bool deleteLine(int lineId);

    // 只操作传入的顺序表，适用于编辑副本和整站级联删除。
    static SeqList<LineStop> reverseStops(const SeqList<LineStop>& stops);
    static bool insertStop(SeqList<LineStop>& stops, int index, int stationId,
                           int travelTime, int nextTime = 0);
    static void eraseStop(SeqList<LineStop>& stops, int index, int mergedTime = 0);
    static std::vector<int> arrivalMinutes(const SeqList<LineStop>& stops);
    static int sectionAt(const std::vector<int>& arrival, double minutes);

    // 时间参数用分钟。nextTime 和 mergedTime 省略时按原区间时间推算。
    bool insertStop(int lineId, int direction, int index, int stationId,
                    int travelTime, int nextTime = 0);
    bool removeStop(int lineId, int direction, int index, int mergedTime = 0);

    Route findRoute(int start, int target, Strategy strategy = Strategy::Recommended) const;
    std::vector<int> affectedStations(int start, int lineId) const;
    int componentCount() const;
};

enum class RecordOrder { Original, Passengers, Delay, Departure };

class RecordAPI {
private:
    Database& db;
    int findIndex(int recordId) const;

public:
    explicit RecordAPI(Database& database) : db(database) {}

    int addRecord(const RunRecord& record);
    const RunRecord* getRecord(int recordId) const;
    bool updateRecord(const RunRecord& record);
    bool deleteRecord(int recordId);
    std::vector<RunRecord> listRecords(int lineId = 0, RecordOrder order = RecordOrder::Original) const;
    std::vector<int> hourlyPassengers(int lineId = 0) const;
    int peakHour(int lineId) const;
};

class UserAPI {
private:
    Database& db;

public:
    explicit UserAPI(Database& database) : db(database) {}

    bool addUser(const std::string& username, const User& user);
    bool updateUser(const std::string& username, const User& user);
    bool deleteUser(const std::string& username);
    int login(const std::string& username, const std::string& passwordHash) const;
};
