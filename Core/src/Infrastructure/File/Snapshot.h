#pragma once

#include <cstddef>
#include <string>

namespace smarttransit {

struct TransitTables;

// 13 张业务表共用同一种可读文本格式。索引、用户身份和模拟时钟均不落盘。
constexpr std::size_t maxSnapshotBytes = 16 * 1024 * 1024;
std::string writeSnapshot(const TransitTables& data);
std::string readSnapshot(const std::string& text, TransitTables& draft);
std::string readFile(const std::string& name, std::string& text, bool& found);
std::string writeFile(const std::string& name, const std::string& text);

} // namespace smarttransit
