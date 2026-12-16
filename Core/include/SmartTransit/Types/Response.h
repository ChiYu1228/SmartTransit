#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace smarttransit {

enum class StatusCode {
    Ok,
    InvalidArgument,
    NotFound,
    Conflict,
    NoRoadPath,
    AmbiguousRoadPath,
    PermissionDenied,
    StorageError,
    InternalError
};

template <typename T>
struct Response {
    StatusCode code = StatusCode::InternalError;
    std::string message;
    std::optional<T> data;
    std::optional<std::uint64_t> version;  // 仅访问公交数据时填写快照版本。

    [[nodiscard]] bool ok() const noexcept
    {
        return code == StatusCode::Ok && data.has_value();
    }
};

} // namespace smarttransit
