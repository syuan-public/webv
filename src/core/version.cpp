#include "core/version.h"

namespace webv::core {

std::string_view version() noexcept
{
    return WEBV_VERSION_STRING;
}

}  // namespace webv::core
