#!/bin/sh
set -eu

vcpkg_root=${VCPKG_ROOT:-/opt/vcpkg}
vcpkg_commit=$1
vcpkg_sha512=$2
downloads="$vcpkg_root/downloads"

curl_fetch() {
    curl --fail --location --silent --show-error \
        --retry 4 --retry-all-errors --retry-delay 2 "$@"
}

fetch() {
    url=$1
    destination=$2
    checksum=$3
    curl_fetch "$url" --output "$destination"
    printf '%s  %s\n' "$checksum" "$destination" | sha512sum --check --status
}

fetch_github_asset() {
    api_url=$1
    browser_url=$2
    destination=$3
    checksum=$4
    if ! curl_fetch --header 'Accept: application/octet-stream' \
            "$api_url" --output "$destination"; then
        curl_fetch "$browser_url" --output "$destination"
    fi
    printf '%s  %s\n' "$checksum" "$destination" | sha512sum --check --status
}

mkdir --parents "$vcpkg_root" "$downloads"
fetch \
    "https://codeload.github.com/microsoft/vcpkg/tar.gz/${vcpkg_commit}" \
    "$downloads/vcpkg-source.tar.gz" \
    "$vcpkg_sha512"
tar --extract --gzip --strip-components=1 --directory="$vcpkg_root" \
    --file="$downloads/vcpkg-source.tar.gz"

fetch_github_asset \
    "https://api.github.com/repos/microsoft/vcpkg-tool/releases/assets/812345013" \
    "https://github.com/microsoft/vcpkg-tool/releases/download/2026-11-30/vcpkg-glibc" \
    "$vcpkg_root/vcpkg" \
    "2f108926a18c0c91950c16a61a1544fa17e712849f49af08fe9b98eb19402b8462cd8d9e4ec8c61cc54365860f6d68bc71493cdfc04229616f04982b3e9b7cd6"
chmod 0755 "$vcpkg_root/vcpkg"

fetch \
    "https://cmake.org/files/v4.4/cmake-4.4.5-linux-x86_64.tar.gz" \
    "$downloads/cmake-4.4.5-linux-x86_64.tar.gz" \
    "d25a395e3828998e0cfd06d8fcc7c5ae235a6709e3148b4819ef4c6dae16638cc620f0df0de514015603c765cc2e6e5c210243533c0610662fad6f43b7d220dd"
fetch_github_asset \
    "https://api.github.com/repos/ninja-build/ninja/releases/assets/318865358" \
    "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-linux.zip" \
    "$downloads/ninja-linux-1.13.2.zip" \
    "714b900cf10b7ecb1b641c91f4ef696250c64984e5955a8088e4a538d6e8077f43e55f6da47efcedbe316c68d51a9e98feff51734eb0eac1b17aa85af5698753"
fetch_github_asset \
    "https://api.github.com/repos/NixOS/patchelf/releases/assets/603279781" \
    "https://github.com/NixOS/patchelf/releases/download/0.19.2/patchelf-0.19.2-x86_64.tar.gz" \
    "$downloads/patchelf-0.19.2-x86_64.tar.gz" \
    "93179e369a76e9ad14ec1d9c55a7eabfdd51016b874a55b4d7edfd631ae7022d0075a9cd17a2145bfafc56b5e569cac47fd179b3b283291cbfe9d1dbdd8df69b"

fetch \
    "https://codeload.github.com/google/brotli/tar.gz/v1.2.1" \
    "$downloads/google-brotli-v1.2.1.tar.gz" \
    "460591287d428c8b5a8a2766b5b424d14501fcda12c7118b8f3cc4bfae44b90ac75ca156557f07b6e22542612724d904533e5f70019be07dbbb604c46f03ab69"
fetch \
    "https://codeload.github.com/yhirose/cpp-httplib/tar.gz/v0.69.0" \
    "$downloads/yhirose-cpp-httplib-v0.69.0.tar.gz" \
    "88b6e0506910ba7dd7cc92f1fc32146d665cb2e2e81dd6ec045e46dc5145007a8b82921287fc937cb7fd108d6063d9ce5a7254653661935e9e382a5e28371035"
fetch \
    "https://codeload.github.com/openssl/openssl/tar.gz/openssl-3.5.10" \
    "$downloads/openssl-openssl-openssl-3.5.10.tar.gz" \
    "8da7ce9dee11935eec89ae914cc520d721559b9cf530bef6144b5c582c831464e82da33b6cfb0cbf54a3b4ce77f194a1c695a15b01f9095d5039c174ec38fa69"
fetch \
    "https://codeload.github.com/madler/zlib/tar.gz/v1.4" \
    "$downloads/madler-zlib-v1.4.tar.gz" \
    "67f3ce120210a69aa05cece6f76d5f45b50d947c095169f0d699732d0182d7d04aec1af56a3fc6bbcc2af91a57e099cd73980b17f7d96ad90aeabbeaafbf1cbc"
fetch \
    "https://codeload.github.com/curl/curl/tar.gz/curl-8_23_0" \
    "$downloads/curl-curl-curl-8_23_0.tar.gz" \
    "e1003f374675a6ae50463995a6c705208c4247120093f1fcccf030847161235b3dfc0e40927114ccbc5b4530893990ccb96ec15400ffe4bcb275d26a0499f10e"
fetch \
    "https://codeload.github.com/nlohmann/json/tar.gz/v3.12.0" \
    "$downloads/nlohmann-json-v3.12.0.tar.gz" \
    "6cc1e86261f8fac21cc17a33da3b6b3c3cd5c116755651642af3c9e99bb3538fd42c1bd50397a77c8fb6821bc62d90e6b91bcdde77a78f58f2416c62fc53b97d"
fetch \
    "https://codeload.github.com/JuliaLang/utf8proc/tar.gz/v2.12.0" \
    "$downloads/JuliaLang-utf8proc-v2.12.0.tar.gz" \
    "364ea5a8a7670dda0a863a1ee774a682b8fc1c6ad69b6fe3458a288af2cbecb4bc3fc0913bd588ec47b987bb106e109e3dbbbd68f1e305b60feeb58e18093725"
