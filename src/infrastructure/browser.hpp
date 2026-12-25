#pragma once

#include "webv/core/export.h"

#include <string>

namespace webv::infrastructure {

// Opens the URL in the user's default browser. False when that failed.
WEBV_CORE_EXPORT bool openBrowser(const std::string &url);

}  // namespace webv::infrastructure
