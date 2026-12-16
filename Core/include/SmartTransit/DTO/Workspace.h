#pragma once

#include <cstddef>
#include <string>

namespace smarttransit {

enum class Role { Guest, Passenger, Administrator };
enum class StorageMode { Memory, File, MySQL };

struct OpenOptions {
    StorageMode mode = StorageMode::Memory;
    std::string file;          // UTF-8 路径。File 读写存档，Memory 可指定只读初始示例
    bool sampleIfEmpty = true; // 仅首次打开、没有既有存档时使用示例
};

struct NetworkStats {
    std::size_t stations = 0;
    std::size_t platforms = 0;
    std::size_t lines = 0;
    std::size_t patterns = 0;
    std::size_t vehicles = 0;
    std::size_t trips = 0;
    std::size_t records = 0;
    StorageMode storage = StorageMode::Memory;
    Role role = Role::Guest;
};

} // namespace smarttransit
