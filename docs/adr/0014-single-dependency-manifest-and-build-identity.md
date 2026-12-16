# 0014: Single Dependency Manifest And Build Identity

- Status: Accepted
- Date: 2026-12-12
- Supersedes in part: [0007](0007-backend-container-packaging.md) (dependency source)

## Context

ADR 0007 states that the container uses the pinned manifest baseline, but the
Dockerfile runs `vcpkg install --classic` with its own package list, and the
vcpkg commit is repeated in `vcpkg.json`, the Dockerfile, and Compose. The
install smoke test and the Docker build run the bare executable, which will
start a server once Stage 1 lands. Release builds report a `-dev` version.

## Decision

- `vcpkg.json` is the only dependency list. The container build uses manifest
  mode.
- The vcpkg commit is defined once (`vcpkg.json` `builtin-baseline`); other
  build inputs derive it.
- `webv --version` prints `webv <version>` and exits 0. The smoke test and the
  Docker build call it instead of the bare executable.
- The `-dev` suffix is added only for non-release configurations.
- The install smoke test refuses to delete an install directory outside the
  build tree.

## Consequences

- Adding a dependency to `vcpkg.json` reaches every build.
- Implementation is tracked as build follow-up work; until then the
  Dockerfile does not yet conform to this ADR.
