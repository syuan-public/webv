#include "infrastructure/secure_random.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#else
#include <unistd.h>
#endif

#include <array>
#include <string_view>

namespace webv::infrastructure {
namespace {

using Bytes = std::array<unsigned char, 32>;

bool fillRandom(Bytes &bytes) {
#ifdef _WIN32
    return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                                          BCRYPT_USE_SYSTEM_PREFERRED_RNG));
#else
    return getentropy(bytes.data(), bytes.size()) == 0;
#endif
}

}  // namespace

std::optional<std::string> makeRandomToken() {
    Bytes bytes{};
    if (!fillRandom(bytes)) {
        return std::nullopt;
    }
    constexpr std::string_view digits = "0123456789abcdef";
    std::string token;
    token.reserve(bytes.size() * 2);
    for (const unsigned int byte : bytes) {
        token += digits[byte >> 4U];
        token += digits[byte & 0xFU];
    }
    return token;
}

}  // namespace webv::infrastructure
