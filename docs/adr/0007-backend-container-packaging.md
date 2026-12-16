# 0007: Backend Container Packaging

- Status: Accepted; dependency source superseded by [0014](0014-single-dependency-manifest-and-build-identity.md)
- Date: 2026-12-10

## Context

The backend must remain a single-user local service, but its runtime bundle is
currently defined only as a native build-tree workflow. Docker should exercise
the same shared-library, dependency, asset, persistence, and startup boundaries
as a future release without weakening the loopback-only security default.

The service entry point and startup-secret exchange are not implemented yet.
Container packaging therefore needs a build/install contract that can advance
independently from browser-facing runtime implementation.

## Decision

Build a Linux x64 backend image with a multi-stage Ubuntu build:

- vcpkg dependencies use the pinned manifest baseline and a local
  `x64-linux-static` triplet.
- The build installs `webv`, `webv_core`, and optional web assets through CMake
  into `/opt/webv` rather than running from the build tree.
- The runtime image contains no compiler, vcpkg checkout, package cache, or
  build directory.
- The image runs as UID/GID `10001` with a read-only root filesystem, no Linux
  capabilities, and no privilege escalation.
- Recovery state is stored under `XDG_DATA_HOME=/var/lib/webv`, backed by the
  `webv-data` Compose volume.
- The service binds `0.0.0.0:7080` inside the container only. Docker publishes
  it to `127.0.0.1:${WEBV_PORT:-7080}` on the host.
- The container starts with `--no-browser`.
- OpenSERP uses `WEBV_OPENSERP_BASE_URL`, defaulting to
  `http://host.docker.internal:7000` in Compose.

The default bind address outside the container remains `127.0.0.1`. A fixed
container bind is not permission to expose the service remotely.

## Alternatives Considered

- Windows containers: rejected because the backend release path also needs a
  portable Linux loader story and the existing Windows presets already cover
  native development.
- Dynamic vcpkg libraries copied from `vcpkg_installed`: rejected because it
  makes runtime closure depend on that disposable tree.
- Publishing `0.0.0.0:7080` on the host: rejected because it exposes the local
  service to the network by default.
- Building only a native release bundle: rejected because it does not prove the
  install, loader, non-root, and persistence path early enough.

## Consequences

- CMake must own an install layout with a Linux loader path for
  `libwebv_core.so`.
- The Docker build is available now, but browser-ready container acceptance
  waits for the Stage 1 startup-secret route, session cookie, and health service.
- Remote deployment still requires an explicit design for host binding, TLS,
  authentication, and network policy.
- OpenSERP running on the host requires Docker Desktop host resolution or the
  documented `host-gateway` mapping.
- Frontend asset installation is available when `resources/web` exists; the
  backend image does not claim a complete UI until that stage is implemented.
