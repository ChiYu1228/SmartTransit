#pragma once

#include <memory>
#include <string>

namespace smarttransit {

struct TransitTables;

// 业务层只要求完整读写一份已校验的副本。存储实现负责并发版本与落盘方式。
class TransitStore {
public:
    virtual ~TransitStore() = default;
    virtual std::string load(TransitTables& draft, bool& found) = 0;
    virtual std::string save(const TransitTables& draft) = 0;
    virtual bool owns(const std::string&) const { return false; }
};

std::unique_ptr<TransitStore> fileStore(const std::string& path);
std::unique_ptr<TransitStore> mysqlStore();

} // namespace smarttransit
