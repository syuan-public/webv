#pragma once

#include <optional>
#include <string>

namespace webv::infrastructure {

// 256 bits from the operating system's secure generator, in hexadecimal.
// Nullopt when the system has none to give.
std::optional<std::string> makeRandomToken();

}  // namespace webv::infrastructure
