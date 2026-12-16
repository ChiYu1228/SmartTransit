#include "TransitApplication.h"

namespace smarttransit {

Response<SystemInfo> TransitApplication::systemInfo() const
{
    SystemInfo info{"智能公交管理系统", SMARTTRANSIT_VERSION};
    return {StatusCode::Ok, {}, info, std::nullopt};
}

Response<bool> TransitApplication::done(const std::string& error) const
{
    if (!error.empty()) return fail<bool>(error);
    return ok(true);
}

} // namespace smarttransit
