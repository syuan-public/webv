# Chapter 10: Release And Next Steps

## Outcome

Produce a release build that starts the C++ service from a complete runtime
bundle, serves the built frontend, opens the local workbench, and passes the same
acceptance flow used in development.

## Checkpoint 10.1: Release Build

### Backend

On Windows PowerShell:

```powershell
Set-Location 'D:\Dev_Spaces\webv'
cmake --preset x64-release -DBUILD_TESTING=ON
cmake --build --preset x64-release
ctest --preset x64-release --output-on-failure
```

On native Linux:

```bash
cmake --preset linux-x64-gcc-release -DBUILD_TESTING=ON
cmake --build --preset linux-x64-gcc-release
ctest --preset linux-x64-gcc-release --output-on-failure
```

Expected:

```text
100% tests passed
```

The release test suite should exclude only the opt-in live OpenSERP label.
Recorded adapter tests must still run.

### Release Install

The release presets install into the repository root. Debug installs and the
Docker image (`/opt/webv`) use their own locations.

After the release build, on Windows PowerShell:

```powershell
cmake --install out/build/x64-release
.\bin\webv.exe
```

On native Linux:

```bash
cmake --install out/build/linux-x64-gcc-release
./bin/webv
```

Windows places `webv.exe` and `webv_core.dll` in `.\bin` and the import library
in `.\lib`. Linux places `webv` in `./bin` and `libwebv_core.so` in `./lib`.
Do not pass the repository root as `WEBV_INSTALL_DIR`: the install smoke test
deletes that directory before installing.

### Native Shared Runtime Bundle

The release bundle must contain:

- `webv.exe` on Windows or `bin/webv` in a Linux install tree.
- `webv_core.dll` or the corresponding platform shared object.
- Required dependent C++ runtime artifacts for that native platform.
- Bundled web assets.

Use the build system's install or staging rules to assemble one directory. Do
not rely on the release executable running from the build tree.

Acceptance checks:

- The staged executable starts with `webv_core.dll` beside it on Windows, or
  with an equivalent explicitly configured loader path on another platform.
- The executable and tests are built against the same `webv_core` target; the
  staged executable loads the staged `webv_core` artifact.
- Debug and Release both resolve the expected runtime variant.
- In an isolated copy of the staged bundle, remove `webv_core` and verify that
  startup fails with a loader error rather than selecting another copy. Restore
  the clean bundle afterward.
- The exported symbols are sufficient for executable startup and tests.
- Staging twice is idempotent and does not leave stale runtime libraries.

Explain the result in your journal:

```text
Concept: an import library and a runtime DLL are different artifacts
Evidence: the import library links webv.exe; the DLL must exist when the process starts
Failure learned: a successful link does not prove that the release bundle is complete
```

### Linux Backend Image

The backend container is a Linux x64 Docker image assembled from the
`docker-linux-x64-release` CMake preset. The Dockerfile uses the
`x64-linux-static` vcpkg triplet, then copies the install tree under
`/opt/webv` into a clean Ubuntu runtime image.

Current build evidence from Windows PowerShell:

```powershell
docker compose config --quiet
docker compose build backend
docker compose run --rm --no-deps --entrypoint /bin/sh backend -lc 'test -x /opt/webv/bin/webv && find /opt/webv/lib -maxdepth 1 -name libwebv_core.so -print -quit | grep -q . && test ! -e /opt/vcpkg && id -u'
$containerId = docker compose create backend | Out-Null
$containerId = docker compose ps --all --quiet backend
docker inspect $containerId --format '{{.Config.User}}|{{.HostConfig.ReadonlyRootfs}}|{{json .HostConfig.PortBindings}}|{{json .Mounts}}'
docker compose rm --force --stop backend
```

The Linux shell equivalent uses a lowercase variable:

```bash
docker compose config --quiet
docker compose build backend
docker compose run --rm --no-deps --entrypoint /bin/sh backend -lc 'test -x /opt/webv/bin/webv && find /opt/webv/lib -maxdepth 1 -name libwebv_core.so -print -quit | grep -q . && test ! -e /opt/vcpkg && id -u'
docker compose create backend >/dev/null
container_id=$(docker compose ps --all --quiet backend)
docker inspect "$container_id" --format '{{.Config.User}}|{{.HostConfig.ReadonlyRootfs}}|{{json .HostConfig.PortBindings}}|{{json .Mounts}}'
docker compose rm --force --stop backend
```

Expected:

- The install tree contains `bin/webv` and `lib/libwebv_core.so`.
- `share/webv/web` is present when frontend assets are installed.
- `/opt/vcpkg` is absent from the runtime image.
- The one-off install-tree container runs as UID `10001`.
- The created service container reports user `10001:10001` and
  `ReadonlyRootfs=true`.

This is build and install acceptance only. The service answers `/api/health`,
but container health and browser flow are not accepted until Stage 1 provides the
documented startup-secret route.

### Frontend

On Windows PowerShell:

```powershell
Set-Location 'D:\Dev_Spaces\webv\web'
npm ci
npm run test
npm run build
```

On Linux:

```bash
cd web
npm ci
npm run test
npm run build
```

Expected:

- Unit tests pass.
- Vite reports a successful production build.
- `web/dist/index.html` and `web/dist/assets/` exist.

## Checkpoint 10.2: Bundle Static Assets

### Code To Write

Add an explicit install/copy step to the build. Native bundles may use:

```text
web/dist/index.html
  -> resources/web/index.html
web/dist/assets/*
  -> resources/web/assets/
```

The Linux CMake install tree installs the same files, when present, under
`share/webv/web/`. The image still runs `bin/webv` from `/opt/webv/bin`.

The C++ executable must use the release resource root in release mode and an
explicit development resource root only during development. It must not depend
on the Vite server.

Tests:

- `GET /` serves the bundled index.
- Hashed assets resolve.
- Missing assets return `404`.
- Path traversal is rejected.
- The release binary starts with no network access to port `5173`.

The asset copy step and the runtime-library staging step are separate concerns.
Do not assume that bundling the frontend also bundles `webv_core` or any native
runtime library.

## Checkpoint 10.3: Startup And Browser Launch

### Code To Write

Keep startup sequencing in the composition root:

```text
parse CLI options
-> generate startup secret
-> bind selected CLI address and port
-> register API, SSE, and static routes
-> start worker loop
-> recover interrupted jobs
-> construct launch URL from the public base URL
-> launch default browser, or with --no-browser print the URL once to stdout
-> wait for shutdown
```

Browser launch belongs behind an interface so tests can assert that it was not
called:

```cpp
class BrowserLauncher {
  public:
    virtual ~BrowserLauncher() = default;
    virtual Result<void, LaunchError> open(std::string_view url) = 0;
};
```

The native executable keeps loopback binding as its default. The backend image
does not change that default inside the application; its command explicitly
passes `--bind 0.0.0.0 --port 7080 --no-browser`, and Compose passes
`--public-base-url http://127.0.0.1:${WEBV_PORT:-7080}` so the printed launch
URL, `Host` check, and cookie name match the host-side address. Compose
supplies the safe host boundary with `127.0.0.1:${WEBV_PORT:-7080}:7080`. Container startup must use
the same startup-secret exchange as a native launch; do not add a fixed
container secret or a separate authentication route.

### Test Contract

- `--no-browser` prevents the launcher call and prints the launch URL exactly
  once to standard output, never to a log file.
- The startup secret is rejected after first use or after 300 seconds.
- Port `0` selects an unused loopback port.
- The launch URL contains the startup secret only for the initial exchange.
- The secret is removed from the final browser URL.
- A recovery failure logs a public-safe error and does not expose file paths.
- The process shuts down cleanly when the listener stops.

## Checkpoint 10.4: Container Build And Install Acceptance

This checkpoint does not depend on the startup-secret exchange. It stops before
service startup and browser access.

From the repository root:

```powershell
docker compose config --quiet
docker compose build backend
docker compose run --rm --no-deps --entrypoint /bin/sh backend -lc 'test -x /opt/webv/bin/webv && find /opt/webv/lib -maxdepth 1 -name libwebv_core.so -print -quit | grep -q . && test ! -e /opt/vcpkg && id -u'
$containerId = docker compose create backend | Out-Null
$containerId = docker compose ps --all --quiet backend
docker inspect $containerId --format '{{.Config.User}}|{{.HostConfig.ReadonlyRootfs}}|{{json .HostConfig.PortBindings}}|{{json .Mounts}}'
docker compose rm --force --stop backend
```

Expected:

- The image build uses `Dockerfile`, `docker-compose.yml`, `.dockerignore`, and
  the `docker-linux-x64-release` preset.
- `/opt/webv/bin/webv` and `/opt/webv/lib/libwebv_core.so` exist.
- `share/webv/web` is present when web assets are installed.
- `/opt/vcpkg` and its runtime dependency tree are absent.
- The install-tree check runs as UID `10001`.
- The Compose service is configured as user `10001:10001` with
  `ReadonlyRootfs=true`.
- The `webv-data` volume is mounted at `/var/lib/webv`, and Compose publishes
  only `127.0.0.1:${WEBV_PORT:-7080}:7080`.

## Checkpoint 10.5: Browser-Facing Runtime Acceptance

Begin this checkpoint only after Stage 1 implements the documented
startup-secret exchange. Docker health alone does not prove that the browser
session boundary works.

Run the native release from the clean staged bundle rather than the build tree:

```powershell
Set-Location '<staged-release-directory>'
.\webv.exe --no-browser --port 7311
```

Expected:

- `webv_core.dll` and all required runtime dependencies load successfully.
- The selected loopback port responds.
- The application shell loads assets from the C++ service.
- OpenSERP status is visible.
- No Vite server or developer terminal is required.

Stop the native service after the health check. Repeat once without `--port` and
without `--no-browser` to verify random port selection and browser launch.

The native Linux equivalent from the repository root is:

```bash
export WEBV_OPENSERP_BASE_URL='http://127.0.0.1:7000'
cmake --install out/build/linux-x64-gcc-release --prefix "$PWD/out/install/linux-x64-gcc-release"
./out/install/linux-x64-gcc-release/bin/webv --no-browser --port 7311
```

In another Linux shell, verify the listener:

```bash
ss -ltnp | grep ':7311'
```

The address must remain `127.0.0.1`. For browser access from another machine,
use SSH forwarding to that loopback port; do not switch the native service to a
public bind, and do not claim TLS support.

Then run the container service:

```powershell
Set-Location 'D:\Dev_Spaces\webv'
docker compose up -d backend
docker compose ps backend
docker compose logs --tail 100 backend
$containerId = docker compose ps --all --quiet backend
docker inspect $containerId --format '{{.Config.User}} {{.HostConfig.ReadonlyRootfs}}'
Get-NetTCPConnection -LocalPort 7080 -State Listen -ErrorAction SilentlyContinue |
    Select-Object LocalAddress,LocalPort,State,OwningProcess
```

The Linux shell equivalent is:

```bash
container_id=$(docker compose ps --all --quiet backend)
docker inspect "$container_id" --format '{{.Config.User}} {{.HostConfig.ReadonlyRootfs}}'
ss -ltn 'sport = :7080'
```

Expected:

- `docker compose ps` reports healthy after `/api/health` is live.
- The service runs as `10001:10001` with a read-only root filesystem.
- The host listener is `127.0.0.1:7080`, or the selected `WEBV_PORT`, not
  `0.0.0.0`.
- The documented startup-secret flow establishes the browser session; no
  container-only secret or authentication route is added.
- OpenSERP is reached through `WEBV_OPENSERP_BASE_URL`, defaulting to
  `http://host.docker.internal:7000`.

Stop and recreate the backend once to confirm project and recovery data return
from the `webv-data` volume. Run the Stage 6 acceptance flow, then record:

- Docker or native runtime versions, host OS, shell, and local/remote status.
- Backend image identifier.
- OpenSERP version.
- webv version.
- Search engines used.
- Project size after save.
- Warnings and failed engines.
- Recovery and volume-persistence result.
- Confirmed loopback host publication.

`docker compose down` stops and removes containers while retaining the named
volume. Use `docker compose down --volumes` only when intentionally deleting
project and recovery data. This workflow makes no TLS or remote-access claim.

## Checkpoint 10.6: Create A Local Release Commit

```powershell
git status --short
git diff --stat
git diff
```

Stage explicit files:

```powershell
git add <release files>
git diff --cached
git commit -m "release: prepare first local workbench build"
```

Do not tag or publish until build/install and browser-facing runtime acceptance
both pass.

## Checkpoint 10.7: Code Retrospective

Answer:

1. Which module has the clearest ownership boundary?
2. Which module needed the most rework?
3. Which function combined parsing, mutation, persistence, or publishing?
4. Which test caught a real regression?
5. Which test only mirrored implementation details?
6. Which interface would you redesign before adding another engine?
7. Which graph rule is hardest to change safely?
8. Where does the UI still contain server-side assumptions?
9. Which failure state is least observable to the user?
10. What would you delete before adding the next feature?

## What Comes Next

The later research phase can add:

- A `ResearchFacade` API over search, expansion, extraction, graph inspection,
  notes, and source citations.
- A TypeScript MCP server that exposes those operations to an MCP client.
- An LLM workflow that requests evidence through MCP rather than scraping
  directly.
- Embedding-based relevance behind the existing `RelevanceScorer` port.
- Research reports and source-grounded notes.

Do not start that work until the v1 graph and project contracts are stable.

## Final Self-Check

You should be able to demonstrate:

- One search becomes one inspectable graph expansion.
- One page can be produced by several engines.
- Redirect pages are identified and not extracted.
- Re-rooting preserves the origin.
- Drift is explainable through hops and similarity.
- Unsaved work recovers after a process interruption.
- The service is loopback-only and protected.
- The backend image install tree is non-root, read-only, and loopback-published.
- Container recovery data persists in `/var/lib/webv` across recreation.
- You can name the owner and test for each changed behavior.
