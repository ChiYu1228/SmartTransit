#include <SmartTransit/SmartTransit.h>

#include "Application/TransitApplication.h"

namespace smarttransit {

std::unique_ptr<ISmartTransit> createSmartTransit()
{
    return std::make_unique<TransitApplication>();
}

Response<std::unique_ptr<ISmartTransit>> openSmartTransit(const OpenOptions& options)
{
    auto app = std::make_unique<TransitApplication>();
    const auto error = app->initialize(options);
    if (!error.empty()) return {StatusCode::StorageError, error, {}, {}};
    const auto version = app->networkStats().version;
    return {StatusCode::Ok, {}, std::unique_ptr<ISmartTransit>(std::move(app)), version};
}

} // namespace smarttransit
