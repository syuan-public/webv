#include "infrastructure/static_resources.hpp"

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace webv::infrastructure {
namespace {

// The file that relativePath names, only if it lies inside root once "..",
// absolute paths and symbolic links are resolved.
std::optional<std::filesystem::path> resolveInside(const std::filesystem::path &root,
                                                   std::string_view relativePath)
{
    std::error_code rootError;
    std::error_code targetError;
    const auto base = std::filesystem::canonical(root, rootError);
    const auto target = std::filesystem::weakly_canonical(base / relativePath, targetError);
    if (rootError || targetError) {
        return std::nullopt;
    }
    const auto inside = target.lexically_relative(base);
    if (inside.empty() || *inside.begin() == "..") {
        return std::nullopt;
    }
    return target;
}

}  // namespace

StaticResources::StaticResources(std::filesystem::path root) : root_(std::move(root)) {}

std::optional<std::string> StaticResources::read(std::string_view relativePath) const
{
    const auto path = resolveInside(root_, relativePath);
    std::error_code error;
    if (!path || !std::filesystem::is_regular_file(*path, error)) {
        return std::nullopt;
    }
    std::ifstream file(*path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

}  // namespace webv::infrastructure
