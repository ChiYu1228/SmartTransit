#include <cstdlib>
#include "TransitApplication.h"
#include "Infrastructure/File/Snapshot.h"
#include "SampleData.h"

namespace smarttransit {

std::string TransitApplication::initialize(const OpenOptions& options)
{
    mode_ = options.mode;
    if (mode_ == StorageMode::File) store_ = fileStore(options.file);
    if (mode_ == StorageMode::MySQL) store_ = mysqlStore();

    TransitTables draft;
    bool found = false;
    if (store_) {
        const auto error = store_->load(draft, found);
        if (!error.empty()) return error;  // 读取失败不能覆盖现有存档
    }
    // 外部示例只在启动时读一次。内存模式不绑定存档，编辑不会回写示例或默认数据。
    if (mode_ == StorageMode::Memory && !options.file.empty()) {
        auto error = fileStore(options.file)->load(draft, found);
        if (!error.empty()) return error;
        if (!found) return "找不到示例文件 " + options.file;
    }
    if (!found && options.sampleIfEmpty) fillSample(draft);
    auto error = data_.commit(draft);
    if (!error.empty()) return error;
    if (store_ && !found) {
        error = store_->save(data_);
        if (!error.empty()) return error;
    }
    data_.store = store_.get();
    return {};
}

Response<Role> TransitApplication::login(const std::string& account, const std::string& password)
{
    // 仅用于演示两种权限。切换身份前清理上一位管理员尚未确认的操作。
    logout();
    const char* passenger = std::getenv("SMARTTRANSIT_PASSENGER_PASSWORD");
    const char* admin = std::getenv("SMARTTRANSIT_ADMIN_PASSWORD");
    if (account == "passenger" && passenger && *passenger && password == passenger) role_ = Role::Passenger;
    else if (account == "admin" && admin && *admin && password == admin) role_ = Role::Administrator;
    else return fail<Role>("账号或密码不正确", StatusCode::PermissionDenied);
    return ok(role_);
}

Response<Role> TransitApplication::logout()
{
    stations_.cancelRemoval();
    role_ = Role::Guest;
    return ok(role_);
}

Response<NetworkStats> TransitApplication::networkStats() const
{
    NetworkStats counts;
    counts.stations = data_.stations.size();
    for (auto id : data_.stationNodes.keys()) {
        if (data_.stationNodes.find(id)->kind == NodeKind::Platform) ++counts.platforms;
    }
    counts.lines = data_.lines.size();
    counts.patterns = data_.patterns.size();
    counts.vehicles = data_.vehicles.size();
    counts.trips = data_.trips.size();
    counts.records = data_.runRecords.size();
    counts.storage = mode_;
    counts.role = role_;
    return ok(counts);
}

Response<bool> TransitApplication::exportData(const std::string& file) const
{
    if (!isAdmin()) return denied<bool>();
    if (store_ && store_->owns(file)) return fail<bool>("请为备份选择不同的文件名");
    auto error = writeFile(file, writeSnapshot(data_));
    if (!error.empty()) return fail<bool>(error, StatusCode::StorageError);
    return ok(true);
}

Response<bool> TransitApplication::importData(const std::string& file, std::uint64_t expectedVersion)
{
    if (!isAdmin()) return denied<bool>();
    if (expectedVersion != data_.version) return fail<bool>("数据已变化，请重新确认导入", StatusCode::Conflict);
    std::string text;
    bool found = false;
    auto error = readFile(file, text, found);
    if (!error.empty()) return fail<bool>(error, StatusCode::StorageError);
    if (!found) return fail<bool>("找不到指定的存档", StatusCode::NotFound);

    TransitTables draft;
    draft.version = data_.version;
    error = readSnapshot(text, draft);
    if (!error.empty()) return fail<bool>(error);
    return done(data_.commit(draft));
}

Response<bool> TransitApplication::resetDemo(std::uint64_t expectedVersion)
{
    if (!isAdmin()) return denied<bool>();
    if (expectedVersion != data_.version) return fail<bool>("请刷新后再恢复演示数据", StatusCode::Conflict);
    TransitTables draft;
    draft.version = data_.version;
    fillSample(draft);
    return done(data_.commit(draft));
}

Response<bool> TransitApplication::setSimulationTime(std::optional<std::int64_t> now)
{
    if (now && *now < 0) return fail<bool>("模拟时刻不能为负");
    data_.simulationTime = now;
    return ok(true);
}

} // namespace smarttransit
