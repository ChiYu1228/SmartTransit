#pragma once

#include <SmartTransit/Interface/ISmartTransit.h>
#include <SmartTransit/Types/Id.h>
#include <SmartTransit/Types/SimulationClock.h>

#include <memory>

namespace smarttransit {

[[nodiscard]] std::unique_ptr<ISmartTransit> createSmartTransit();

// 正式入口可挂载本地文件或 MySQL，也可直接打开独立的内存演示。
[[nodiscard]] Response<std::unique_ptr<ISmartTransit>> openSmartTransit(const OpenOptions& options = {});

} // namespace smarttransit
