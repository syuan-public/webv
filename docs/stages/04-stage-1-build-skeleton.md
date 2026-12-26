# Stage 1: Build Skeleton

## Outcome

Create a minimal C++ executable that:

- Builds with CMake and vcpkg.
- Starts on an ephemeral or explicitly selected loopback port.
- Exposes unauthenticated `GET /api/health`.
- Returns a stable JSON health payload.
- Serves a small development page.
- Establishes an authenticated local session before protected routes exist.
- Has automated tests for the HTTP and session boundaries.

No OpenSERP client, graph model, job system, or React application belongs in
this stage.

## Checkpoint 1.1: Reproducible Build

### Code To Write

Add these files:

- `vcpkg.json`: manifest with `cpp-httplib`, `nlohmann-json`, `curl`,
  `utf8proc`, and `gtest`.
- `CMakeLists.txt`: C++20 project, executable target, test target, and
  dependency linkage.
- `CMakePresets.json`: Debug, Release, and test presets for Windows MSVC/Ninja,
  release and test presets for the Docker image, and optional Linux GCC/Clang
  presets for development.
- `cmake/triplets/x64-linux-static.cmake`: release triplet for the Linux
  backend image.
- `Dockerfile`, `.dockerignore`, and `docker-compose.yml`: backend container
  build, test, runtime, and loopback-publishing contract.
- `src/core/version.hpp` and `src/core/version.cpp`: one small exported version
  function so `webv_core` contains real shared-library code immediately.
- `src/main.cpp`: minimal `main()` that returns success before the server code
  exists.
- `tests/build/shared_library_test.cpp`: a test that calls the exported version
  function and verifies the linked target is shared.
- `tests/build/install_smoke_test.cmake`: installs a clean runtime tree and runs
  the staged executable.

Suggested CMake target split:

```text
webv_core        SHARED library for API/application/infrastructure code later
webv             executable containing main.cpp and the composition root
webv_tests       test executable registered with CTest
```

Use one `webv_core` shared library. Do not split `domain`, `application`, or
`infrastructure` into separate runtime libraries.

Do not create empty `domain`, `application`, or `infrastructure` directories.
Create those target directories in the stage that first gives them code.

### Code Steps

1. Declare the vcpkg dependencies and enable a fixed manifest baseline.
2. In `CMakeLists.txt`, set C++20, warnings, and the executable output name
   `webv`.
3. Declare `webv_core` with explicit `SHARED` linkage and link `webv` and
   `webv_tests` to that target. Do not use `BUILD_SHARED_LIBS` to decide its
   linkage.
4. Generate an export header for `webv_core`, hide symbols by default, and
   export only the small version API needed by the executable and tests.
5. Make the test fail unless `TYPE` on `webv_core` is `SHARED_LIBRARY`, and
   call `webv::core::version()` so a missing export fails during linking.
6. Make `webv_core` discoverable beside `webv` and `webv_tests` during
   development, or provide an equivalent build-tree runtime path. Apply the
   same rule to Debug and Release.
7. Link `cpp-httplib`, `nlohmann_json`, and the platform libraries required by
   HTTPS support. Link `GTest::gtest` only into the test target.
8. Put discoverable tests in CTest with `include(CTest)` and
   `gtest_discover_tests`.
9. Keep one consistent Ninja generator per platform. Use MSVC on Windows and
   GCC in the Docker image; do not mix generator or runtime assumptions across
   Debug and Release.
10. Keep `main.cpp` as a thin composition root. It should parse options and call
   application-owned startup code once that code exists.
11. Add CMake install rules for `webv`, `webv_core`, and optional
    `resources/web` assets. The Linux executable must find `libwebv_core.so`
    through an install-time loader path.
12. Install Windows runtime dependencies into the same executable directory so
    a staged build does not depend on `vcpkg_installed`.
13. Add a Docker build preset using the pinned vcpkg manifest and
    `x64-linux-static` triplet. The manifest is the only dependency list and
    holds the only copy of the vcpkg commit; a new commit also needs a new
    `VCPKG_SHA512` in the Dockerfile and Compose file. The image must install to `/opt/webv` and must
    not copy a vcpkg tree into the runtime stage.
14. Add a Docker `test` stage on top of the same dependency stage, and a Compose
    service `tests` that runs it. It uses the preset `docker-linux-x64-test`,
    which is the release preset with tests on.
15. On Linux development hosts, keep vcpkg as the preferred dependency source,
    with system package fallbacks for `cpp-httplib`, `CURL`, and `utf8proc`.

CI-oriented CMake options are opt-in so local builds stay fast:

- `WEBV_WARNINGS_AS_ERRORS=ON` promotes first-party compiler warnings.
- `WEBV_ENABLE_CLANG_TIDY=ON` and `WEBV_ENABLE_CPPCHECK=ON` run static analysis
  during compilation and fail clearly when the tool is unavailable. `.clang-tidy`
  selects the checks.
- `WEBV_ENABLE_MSVC_ANALYZE=ON` runs the MSVC code analyzer (`/analyze`) during
  compilation. It is the only analyzer that sees the Windows-only code.
- `WEBV_ENABLE_ASAN=ON` and `WEBV_ENABLE_UBSAN=ON` add sanitizer flags, and any
  finding ends the process. MSVC supports ASan but not UBSan. On Windows, UBSan
  needs clang-cl, where a finding stops the process without a message; run the
  `sanitizers` service to see the diagnostic.
- `WEBV_ENABLE_COVERAGE=ON` enables GCC/Clang coverage and creates a `coverage`
  target that writes `coverage/coverage.xml` for Codecov plus an HTML report.

`CMAKE_EXPORT_COMPILE_COMMANDS=ON` is set for editor, clang-tidy, cppcheck, and
CI tooling.

### Verification

On Windows PowerShell:

```powershell
Set-Location 'D:\Dev_Spaces\webv'
& 'C:\vcpkg\vcpkg.exe' install --triplet x64-windows
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --preset x64-debug --output-on-failure
cmake --install out/build/x64-debug --config Debug --prefix out/install/smoke
& "$PWD\out\install\smoke\bin\webv.exe" --version
```

In Docker, from any host:

```powershell
docker compose run --rm --build tests
```

The suite includes the install smoke test, which installs a clean tree and runs
the staged executable. For native Linux builds while editing, see
[Linux Without Docker](02-environment.md#linux-without-docker-optional).

### Gate

- Configure succeeds from the repository root.
- Every point below holds on Windows and in the Docker `tests` service.
- Build succeeds with no source placeholder modules and produces the
  `webv_core` shared-library artifact.
- CTest discovers the initial test target, and the executable and test target
  both link `webv_core` rather than compiling duplicate core objects.
- The shared-library test passes and would fail at link time if the exported
  version function were removed.
- The install smoke test passes and the staged executable finds its staged
  `webv_core` artifact.
- No application feature has started.

### Build And Packaging Checks

`tests/integration/webv_process_test.cpp` runs the built `webv` executable on
both targets: serving, a busy port, and `--bind`. The `internal_error` response
is checked on Linux only, because the test relies on an address space limit.
AddressSanitizer cannot run under that limit, so its builds leave the test out.
`tests/integration/webv_process.hpp` holds the process launcher for each system.

The suite also runs `webv.build.*` tests (`tests/build/*_test.cmake`):

- All platforms: the dependency list and vcpkg commit live only in the vcpkg
  manifest, and other pinned values agree across the Dockerfile and Compose
  file; the install smoke test fails on a bad
  install and never deletes a directory outside the build tree.
- Linux, including the `tests` service: `webv_core` exports only its public
  API; CMake options take effect; `prepare-vcpkg.sh` handles fallback and
  checksum failure offline.
- Any host with the Docker CLI, including Windows: the Compose service stays
  loopback-only and hardened, and the `webv-backend:local` image resolves its
  libraries, runs as uid 10001, and answers `/api/health` with a read-only root
  and no capabilities. The image checks are skipped when the image does not
  exist. They do not rebuild the image, so run `docker compose build backend`
  first to check current code. The `tests` service has no Docker CLI and does
  not include these checks.

On Windows, `webv_tests` leaves out the symbolic link tests
(`StaticResourcesOnDisk.*Link*`) when it cannot create a link, which needs
Developer Mode or an administrator shell. They are then missing from CTest and
Test Explorer instead of being reported as skipped. The unreadable-file test does
not exist on Windows.

### Continuous Integration

`.github/workflows/ci.yml` runs on every push and pull request. All jobs must
pass:

| Job | Same check locally |
| --- | --- |
| `lint: workflow and Dockerfile` | actionlint and hadolint, from their Docker images |
| `linux: tests` | `docker compose run --rm --build tests` |
| `linux: sanitizers` | `docker compose run --rm --build sanitizers` |
| `linux: analysis` | `docker compose run --rm --build analysis` |
| `linux: backend image` | `docker compose build backend`, then `ctest -R "webv.build.(compose|container)"` |
| `windows: x64-debug` | Preset `x64-debug` with `-DWEBV_WARNINGS_AS_ERRORS=ON` |
| `windows: x64-analyze` | Configure and build preset `x64-analyze` |
| `windows: x64-asan-debug` | Preset `x64-asan-debug` |
| `windows: x64-clang-cl-ubsan` | Preset `x64-clang-cl-ubsan`; needs clang-cl |

The `linux: dependencies` job only compiles the vcpkg libraries and caches them
for the other Linux jobs. The `analysis` service checks formatting against
`.clang-format`, runs shellcheck on the Docker scripts, and builds with
clang-tidy, cppcheck, and warnings as errors.

## Checkpoint 1.2: CLI And Health Route

### Code To Write

Add:

- `src/api/cli_options.hpp`
- `src/api/cli_options.cpp`
- `src/api/http_server.hpp`
- `src/api/http_server.cpp`
- `src/api/health.hpp`
- `src/api/health.cpp`
- `tests/integration/health_route_test.cpp`

Define a small public shape:

```cpp
struct CliOptions {
    std::string bindAddress = "127.0.0.1";
    std::uint16_t port = 0;
    bool openBrowser = true;
    bool printVersion = false;           // --version: print and exit 0
    bool printHelp = false;              // --help: print and exit 0
    std::string publicBaseUrl;           // --public-base-url; empty = bound origin
    std::filesystem::path resourceRoot;  // --resource-root; empty = no static files
};

struct ServerBinding {
    std::string host;
    std::uint16_t port;
};

class HttpServer {
  public:
    explicit HttpServer(CliOptions options);
    std::variant<ServerBinding, StartError> start();
    void wait();                         // blocks until the listener ends
    void stop();
};

nlohmann::json makeHealthPayload();
```

Use `127.0.0.1` explicitly. Port `0` asks the operating system for an unused
port. `start()` must return the actual port so a test or launcher does not
guess it.

### Code Steps

1. Parse `--bind`, `--port`, `--no-browser`, `--public-base-url`,
   `--resource-root`, and `--version` into `CliOptions`. `--version` prints `webv <version>` and exits
   0 before any server setup; the install smoke test and Docker build call it
   ([ADR 0014](../adr/0014-single-dependency-manifest-and-build-identity.md)).
2. Make `127.0.0.1` the default bind address. The container image is the only
   checked-in configuration that selects `0.0.0.0`.
3. Reject missing, negative, or out-of-range port values with a readable error.
   Reject unknown options and stray arguments too: print the offending argument
   and exit 1, so a typo is never silently ignored.
4. Register `GET /api/health`.
5. Keep health payload construction in `makeHealthPayload()`, not inside the
   logging, browser, or server setup code.
6. Bind the server to the parsed address before listening.
7. Return the bound port from startup. A port that is already taken is a
   startup error; do not let two processes share it (`SO_REUSEPORT`).
8. Route runtime startup through a composition function so tests can start a
   server without launching a browser.

The exact response remains:

```json
{
  "status": "ok",
  "service": "webv",
  "version": "0.1.0-dev"
}
```

### Test Contract

The integration test should:

1. Start a server with port `0`.
2. Read the selected port from `ServerBinding`.
3. Send `GET /api/health`.
4. Assert status `200`.
5. Assert the content type contains `application/json`.
6. Compare the stable field values.
7. Stop the server during test teardown.

The test must not launch a browser.

### Verification

Windows PowerShell:

```powershell
ctest --preset x64-debug --output-on-failure
```

Manual check in one terminal:

```powershell
& "$PWD\out\build\x64-debug\webv.exe" --port 7311 --no-browser
```

In another terminal:

```powershell
Invoke-RestMethod -Uri 'http://127.0.0.1:7311/api/health' | ConvertTo-Json
```

Docker:

```powershell
docker compose run --rm --build tests
docker compose up -d --build backend
Invoke-RestMethod -Uri 'http://127.0.0.1:7080/api/health' | ConvertTo-Json
docker compose down
```

In a Linux shell, use `curl --fail --silent http://127.0.0.1:7080/api/health`
for the request.

### Gate

- Automated health test passes.
- Port `0` works.
- Manual health request returns the documented JSON.
- The process does not open a browser with `--no-browser`.

## Checkpoint 1.3: Development Page

### Code To Write

Add one real asset:

- `resources/dev/index.html`

Add a route handler in the API layer that reads the asset through a configured
resource root. Do not add React yet.

The page should:

- Display `webv development shell`.
- Fetch `/api/health`.
- Render `status`, `service`, and `version`.
- Show a readable error when the request fails.

### Code Steps

1. Add an explicit resource-root setting to the server configuration.
2. Read and serve `index.html` for `GET /`.
3. Keep filesystem access in the infrastructure-backed static resource
   provider, not in the health handler.
4. In the page, call only the relative `/api/health` URL.
5. Return a controlled `404` for a missing resource instead of leaking an
   absolute path.
6. Set the root with `--resource-root <dir>`. It has no default: without it,
   `GET /` returns `404`.

### Test Contract

Add tests for:

- `GET /` returns `200` and HTML.
- The response contains the development shell text.
- A missing static resource returns `404`.
- The static handler cannot escape the configured resource root.

### Verification

Run both test suites as in Checkpoint 1.2. Then, on Windows, from the repository
root:

```powershell
.\out\build\x64-debug\webv.exe --port 7311 --no-browser --resource-root resources/dev
```

Open `http://127.0.0.1:7311/` and check that `status`, `service`, and `version`
appear. The backend image does not contain the development page.

### Gate

- Opening the served page displays health data.
- No inline absolute API URL exists.
- Static resource path traversal is rejected.

## Checkpoint 1.4: Local Session Boundary

### Contract

The launch route is settled in `docs/api.md` and
[ADR 0008](../adr/0008-session-launch-and-local-hardening.md):

- `GET /api/session/launch?secret=...` sets the cookie and answers `303` to `/`.
- The startup secret is single-use and expires 300 seconds after startup.
- A native launch opens the launch URL in the default browser.
- With `--no-browser`, or when no browser opens, the launch URL is printed once
  to standard output and never written to a log file.
- Everything under `/api` except health and launch needs a session. Static files
  do not, because they hold no user data.
- `Host` must match the public base URL authority or the bound loopback
  authority; otherwise `403 forbidden`.
- The cookie is `webv_session_<public-port>`.
- `POST /api/session/logout` revokes the session.

### Code To Write

Add:

- `src/api/session_store.hpp`
- `src/api/session_store.cpp`
- `src/api/auth_middleware.hpp`
- `src/api/auth_middleware.cpp`
- `src/api/origin.hpp`
- `src/api/origin.cpp`
- `src/infrastructure/secure_random.hpp`
- `src/infrastructure/secure_random.cpp`
- `src/infrastructure/browser.hpp`
- `src/infrastructure/browser.cpp`
- `tests/unit/session_store_test.cpp`
- `tests/integration/session_test.cpp`

Suggested responsibilities:

```cpp
class SessionStore {
  public:
    SessionStore(SessionTokens tokens, TimePoint startedAt);
    bool redeem(std::string_view startupSecret, TimePoint now);
    bool isAuthenticated(std::string_view sessionId) const;
    void revoke();
};

std::optional<Origin> parseOrigin(std::string_view url);
std::optional<std::string> makeRandomToken();
bool openBrowser(const std::string &url);
```

The startup secret works once, so a service run has at most one session, and the
store holds one. It takes the time as an argument, so that a test can check the
expiry without waiting. Use a steady clock: a change of the system time must not
extend the secret.

Generate the startup secret and the session ID with the operating system's secure
random source (`getentropy` on Linux, `BCryptGenRandom` on Windows), and compare
them in constant time. Do not log either value. The single permitted disclosure
is the one-time launch URL printed to standard output.

### Code Steps

1. Generate the startup secret and the session ID during process startup. Reject
   a `--public-base-url` that is not an http or https origin.
2. Validate the secret only on `/api/session/launch`; mark it used on first
   success and reject it after 300 seconds.
3. Set the session ID as the `HttpOnly`,
   `SameSite=Strict`, `Path=/` cookie `webv_session_<public-port>`.
4. Reject invalid, used, or expired startup secrets without creating a session.
5. Add a `Host` check before routing, then middleware that checks the session
   cookie for protected routes.
6. Leave `/api/health` and the launch route outside the session middleware.
7. Require a session for every `/api` path by default, so that a new route is
   protected without further code. An unknown path then answers `401` without a
   session and `404` with one, which the tests use as the protected route.
8. Redirect to a clean URL so the startup secret does not remain in the address
   bar.
9. Open the launch URL in the default browser unless `--no-browser` is set.
   Discard the launcher's output, which can repeat the URL.

### Test Contract

- Missing cookie returns `401`.
- Invalid startup secret does not create a session.
- A used or expired startup secret returns `401`.
- A foreign `Host` header returns `403`.
- Logout revokes the session.
- Valid startup secret creates the expected cookie attributes.
- A valid cookie reaches the protected test route.
- Health succeeds without the cookie.
- The startup secret does not appear in the redirect target or logs.
- A native launch passes the launch URL to the browser and does not print it.
  This runs on Linux only, with a stand-in for `xdg-open`; on Windows, check it
  by hand.

### Verification

Run both test suites as in Checkpoint 1.2. Then, on Windows, from the repository
root:

```powershell
.\out\build\x64-debug\webv.exe --port 7311 --resource-root resources/dev
```

The browser opens, and the address bar ends at `http://127.0.0.1:7311/` without
the secret. The browser's developer tools show the cookie `webv_session_7311`.

For the container, open the link from the log. The image has no page yet, so `/`
answers `404` after the sign-in:

```powershell
docker compose up -d --build backend
docker compose logs backend
docker compose down
```

### Gate

Do not implement project routes until every session test passes.

## Checkpoint 1.5: Backend Container Package

### Behavior

Build a backend image from the same shared-library and install contract used by
the native release. The image is Linux x64, runs as a non-root user, and exposes
only host loopback through Compose.

This checkpoint does not depend on the startup-secret exchange. Browser
readiness remains blocked until Checkpoint 1.4 defines and implements it.

### Files

- `Dockerfile`
- `.dockerignore`
- `docker-compose.yml`
- `cmake/triplets/x64-linux-static.cmake`
- `CMakePresets.json` presets `docker-linux-x64-release` and
  `docker-linux-x64-test`
- `CMakeLists.txt` install rules
- `tests/build/install_smoke_test.cmake`
- `tests/build/container_image_test.cmake`
- `tests/build/container_health_test.cmake`

### Runtime Contract

```text
host browser
  -> 127.0.0.1:${WEBV_PORT:-7080}
  -> webv backend container, 0.0.0.0:7080
  -> /opt/webv/bin/webv --bind 0.0.0.0 --port 7080 --no-browser
       --public-base-url http://127.0.0.1:${WEBV_PORT:-7080}
```

- The runtime stage contains no compiler, vcpkg checkout, or build directory.
- `/opt/webv/lib/libwebv_core.so` is found through an install-time loader path.
- The process uses UID/GID `10001`.
- `/var/lib/webv` is the writable application-data volume and is exposed through
  `XDG_DATA_HOME`.
- `WEBV_OPENSERP_BASE_URL` defaults to
  `http://host.docker.internal:7000` in Compose.
- The container root filesystem is read-only and all Linux capabilities are
  dropped.

### Verification

```powershell
Set-Location 'D:\Dev_Spaces\webv'
docker compose config --quiet
docker compose run --rm --build tests
docker compose build backend
docker run --rm webv-backend:local --version
ctest --preset x64-debug -R "webv.build.(compose|container)"
```

`docker run` prints `webv <version>` without a `-dev` suffix and exits. Its
purpose here is to prove that the installed executable and shared library load
outside the build tree. The last command checks the Compose file and the image
just built; it needs a configured build tree on the host.

### Gate

- `docker compose config --quiet` succeeds.
- The Linux image builds with the pinned manifest and static triplet.
- The runtime image has no vcpkg or build tree.
- The staged binary reports its version with all shared libraries resolved.
- Compose publishes port `7080` only on host `127.0.0.1` by default.
- No browser, public endpoint, schema, graph, or scoring behavior is changed.
- Browser-facing container acceptance is not claimed before the local session
  boundary passes.

## Stage 1 Review

Run the review on Windows with Docker Desktop, so that one host covers both
targets. Otherwise run the CTest line on Windows and the rest on any Docker host.

```powershell
git status --short
git diff --stat
git diff
docker compose config --quiet
docker compose run --rm --build tests
docker compose build backend
ctest --preset x64-debug --output-on-failure
```

Commit only after:

- Configure, build, and tests pass.
- The `x64-debug` preset passes from a clean build tree, and the `tests` service
  passes.
- Health works on an explicit and ephemeral port.
- The development page calls health successfully.
- Authentication behavior is tested.
- The install smoke test and backend image build pass.
- Compose exposes the service only on host loopback.
- The startup route is documented before implementation.
- No graph, OpenSERP, job, or React feature has been started.
