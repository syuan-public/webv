#include "api/health.hpp"

#include "core/version.hpp"

namespace webv::api {

nlohmann::json makeHealthPayload()
{
    return {{"status", "ok"}, {"service", "webv"}, {"version", core::version()}};
}

}  // namespace webv::api
