#!/bin/sh
# Formatting, linting, and static analysis: docker compose run --rm --build analysis
set -eu

shellcheck cmake/docker/*.sh
find src tests \( -name '*.cpp' -o -name '*.hpp' \) -exec clang-format --dry-run --Werror {} +

# clang-tidy, cppcheck, and warnings as errors run as part of the build. Keep
# going after a failure, to report the findings of every file.
cmake --preset docker-linux-x64-analysis
cmake --build --preset docker-linux-x64-analysis -- -k 0
