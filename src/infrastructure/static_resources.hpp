#pragma once

#include "webv/core/export.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace webv::infrastructure {

// Reads static assets from one configured directory. Only this class touches
// the filesystem for assets; HTTP handlers ask it for content.
class StaticResources {
  public:
    WEBV_CORE_EXPORT explicit StaticResources(std::filesystem::path root);

    // The file's bytes, or nullopt when it cannot be read.
    WEBV_CORE_EXPORT std::optional<std::string> read(std::string_view relativePath) const;

  private:
    std::filesystem::path root_;
};

}  // namespace webv::infrastructure
