# Appendices

## C++ Checkpoint Checklist

Before writing a C++ checkpoint:

- Name the input command or value type.
- Name the output result or public snapshot type.
- Identify the owning layer.
- Decide which part is a pure function.
- Identify every external effect.
- Define the failure result.
- List the focused test file.

When implementing:

1. Add or extend the type in the narrowest owning header.
2. Add the normalizer or validator as a pure function.
3. Add the port if an external system is needed.
4. Add the application orchestration.
5. Add the API mapper or route.
6. Add the infrastructure adapter.
7. Run the focused test.
8. Run the relevant suite.

Do not start with the HTTP handler when the domain rule is still undefined.

## C++ Test Shapes

### Pure Rule

```cpp
TEST(PageKeyResolverTest, RemovesTrackingParameters) {
    const auto identity = resolveDirectPageKey(
            "https://example.com/a?utm_source=test&id=7");

    ASSERT_TRUE(identity.has_value());
    EXPECT_EQ(identity->key, "direct:https://example.com/a?id=7");
}
```

The test needs no server, thread, file, or wall clock.

### Repository Or Port Boundary

```cpp
TEST(ExpansionServiceTest, AppliesNoMutationWhenAllEnginesFail) {
    MemoryProjectRepository repository(makeProjectAtRevision(4));
    FailingSearchProvider provider;
    ExpansionService service(repository, provider);

    const auto result = service.execute(makeExpansionCommand());

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(repository.currentRevision(), 4);
}
```

The test proves atomic failure without depending on OpenSERP.

### HTTP Boundary

```cpp
TEST(HealthRouteTest, ReturnsStablePayload) {
    TestServer server = TestServer::startOnLoopbackPortZero();

    const auto response = server.get("/api/health");

    EXPECT_EQ(response.status, 200);
    EXPECT_EQ(response.json.at("status"), "ok");
    EXPECT_EQ(response.json.at("service"), "webv");
}
```

The test owns server startup and teardown.

## TypeScript State Patterns

Keep API parsing, controllers, and reducers separate:

```ts
// api-client.ts
async function requestExpansion(
  projectId: ProjectId,
  command: ExpansionCommand,
): Promise<QueuedJob> {
  return post(`/api/projects/${projectId}/expansions`, command);
}

// workspace-controller.ts
async function expandTopic(
  store: WorkspaceStore,
  command: ExpansionCommand,
): Promise<void> {
  store.addPendingExpansion(command);
  const job = await requestExpansion(command.projectId, command);
  store.attachExpansionJob(command.topicId, job.jobId);
}

// graph-patch-reducer.ts
function applyCompletedExpansion(
  state: WorkspaceState,
  event: ExpansionCompletedEvent,
): WorkspaceState {
  return applyGraphPatch(
    clearPendingExpansion(state, event.topicId),
    event.patch,
  );
}
```

Presentation components receive data and callbacks. They do not call `fetch`
and mutate graph state in the same method.

## Function Size Decisions

Split a function when it contains:

- Request parsing and domain mutation.
- Upstream parsing and graph mutation.
- Pure scoring and persistence.
- More than one external side effect.
- Several independent decisions that can be named.

An orchestration method may be 20 to 35 lines when most lines are named calls.
It should read like the flow in [code-flow.md](../code-flow.md), not like a
single implementation of every stage.

## How To Review A Diff

Read in this order:

1. `git diff --stat` to spot unexpected scope.
2. Public interfaces and schema fields.
3. Tests.
4. Production code.
5. Error and cancellation paths.
6. Configuration and dependency changes.

Ask:

- Is every changed file needed for this checkpoint?
- Does any module import in the wrong direction?
- Did an OpenSERP DTO escape infrastructure?
- Is any function too broad?
- Is an effect hidden in a normalizer or validator?
- Is the test checking behavior or exact implementation?
- Was an existing test changed, deleted, skipped, or weakened, and did I approve
  it?
- For a domain rule, did the test fail before the implementation was written?
- Is a default silently chosen?
- Is a failure hidden?
- Can I name the owner of each rule?
- Which test would fail if this behavior regressed?

## Learning Journal Template

Copy this into your own notes, not into `work/`.

```text
Date:
Manual chapter:
Checkpoint:

Goal:

Before coding, I expected:

Input:
Owner:
Pure rule:
External effect:
Output:
Failure:

Files and symbols planned:

Test written:
Initial failure:
Why that failure proved the gap:

Implementation summary:
Commands run:
Final result:

What I personally reviewed:
What changed outside the first plan:

Concept learned:
New term:
Failure mode learned:

Open question:
Next checkpoint:
```

## Commit Convention

Suggested prefixes:

- `docs:`
- `build:`
- `domain:`
- `api:`
- `openserp:`
- `graph:`
- `web:`
- `test:`
- `fix:`
- `release:`

One commit should represent one reviewed checkpoint. Do not combine unrelated
build, schema, and behavior changes.

## Master Troubleshooting Table

| Symptom | Meaning | First action |
| --- | --- | --- |
| `docker` missing on Windows | Command ran in the wrong shell | Use Windows PowerShell with Docker Desktop running |
| Linux host has no `gcc`, `g++`, CMake, or Ninja | The optional native toolchain is not installed | Use `docker compose run --rm --build tests`, or install the packages from Chapter 2 |
| vcpkg does not install `x64-linux` dependencies | Bootstrap or manifest install was run from the wrong directory | Run `"$HOME/vcpkg/vcpkg" install --triplet x64-linux` from the repository root |
| A configure or test preset is missing | CMake ran outside the repository, or the preset belongs to another host system | Run `cmake --list-presets=all` from the repository root |
| Release test preset is missing | CMake is outside the repository or the preset file is stale | Use `ctest --preset x64-release --output-on-failure` |
| A test passes on Linux but fails in the `tests` service | The image uses static vcpkg libraries and Release options | Trust the service; reproduce with `docker compose run --rm --build tests` |
| OpenSERP on another machine is unreachable at `127.0.0.1:7000` | `127.0.0.1` is the machine that runs webv | Run OpenSERP on that machine or set a reachable `WEBV_OPENSERP_BASE_URL` |
| `docker compose build backend` cannot find a preset or triplet | Build context or Dockerfiles are incomplete | Confirm root `Dockerfile`, `.dockerignore`, and `docker-linux-x64-release`; rebuild from the repository root |
| Backend image stops before health becomes ready | The service failed to start or is not listening on port `7080` | Check `docker compose logs --tail 100 backend` |
| `ReadonlyRootfs` is `false` | Compose service settings were not applied | Run `docker compose config --quiet` and inspect the backend service |
| Backend cannot write recovery data | `XDG_DATA_HOME` or the `/var/lib/webv` volume is missing | Check `docker compose config` and the container mount list |
| Project data disappears after container recreation | The named volume was removed or not mounted | Inspect mounts; avoid `docker compose down --volumes` unless deletion is intended |
| Backend container cannot reach OpenSERP | It is using container-local `127.0.0.1` or the wrong base URL | Use `WEBV_OPENSERP_BASE_URL`; Compose defaults to `http://host.docker.internal:7000` |
| Host port is reachable on `0.0.0.0` | Compose publication was changed | Restore `127.0.0.1:${WEBV_PORT:-7080}:7080`; do not claim TLS or remote support |
| OpenSERP connection refused | Server is stopped or not mapped | Run `docker ps`; start or recreate `serp` |
| Health says engine not ready | Browser engine initialization failed | Restart container and inspect logs |
| Search times out | Engine is slow, blocked, or rate-limited | Retry; inspect OpenSERP logs and stats |
| Search returns no results | Locale, query, engine, or upstream issue | Repeat with `limit=10` and fewer engines |
| Extraction is a verification page | Redirect URL was treated as direct | Block extraction for fallback identity |
| CMake cannot find compiler | Not a Visual Studio x64 developer shell, or the wrong preset | On Windows run `vswhere` and open the x64 developer shell; on Linux verify `gcc`/`g++` |
| Ninja is missing | Native build tooling is incomplete | Repair the Visual Studio C++ workload, or install `ninja-build` on a Linux host |
| vcpkg cannot resolve dependency | Manifest, baseline, or selected triplet is wrong | Check the manifest and use `x64-windows` on Windows; the image uses `x64-linux-static` |
| Windows cannot find `webv_core.dll` | The runtime bundle is incomplete or a stale process is running | Rebuild the bundle, confirm the DLL is beside `webv.exe`, and stop stale processes |
| Tests load a stale `webv_core` | A different DLL is earlier on the loader path | Run the current test target from its build tree and remove stale runtime copies |
| A shared-library export is missing | Visibility or export-macro configuration is wrong | Export the required symbol at the `webv_core` boundary and rebuild both consumers |
| Linux cannot find `libwebv_core.so` | Runtime search path or bundle layout is wrong | Stage the library with the executable and verify RPATH or the documented launch environment |
| A runtime dependency exists in `vcpkg_installed` but not the native release bundle | The app worked from the build tree, but staging did not collect dependent runtime DLLs/shared objects | Configure the install or staging step from CMake/vcpkg runtime dependency information |
| `401` from project API | Session cookie was not established | Launch through the startup URL |
| `409 conflict` | Browser revision is stale | Reload project snapshot and retry |
| `schema_unsupported` | Project uses a newer schema | Do not downgrade in place; use a compatible build |
| SSE events stop | Browser or server connection closed | Reload snapshots, reconnect, and verify sequence |
| Job remains `running` after restart | Job was not marked interrupted | Fix startup recovery before continuing |
| Graph shows duplicate pages | Identity canonicalization is incomplete | Add a failing identity test first |
| Drift is `NaN` or Infinity | Empty or invalid similarity input | Validate scorer inputs and return an explicit error |
| UI freezes during search | Work is blocking the event loop or main thread | Keep jobs off the UI path and render pending state |
| Extended graph is slow | Density exceeds the chosen renderer budget | Switch preset and profile before changing libraries |

## Glossary

- **API**: The HTTP and SSE contract between the browser and C++ service.
- **Application service**: Coordinates one use case across domain ports.
- **Build skeleton**: The Stage 1 targets and early service that prove the
  build/install path but not the browser session flow.
- **Canonical URL**: A normalized identity used to detect the same page.
- **CMake install tree**: The runtime layout produced under `/opt/webv` for the
  backend image.
- **Domain**: Pure project and graph rules.
- **Drift**: The displayed distance from the immutable origin.
- **DTO**: A data shape used at a system boundary.
- **Export macro**: A generated annotation that marks a symbol as part of a
  shared-library boundary.
- **Infrastructure**: The code that talks to OpenSERP, files, or the operating
  system.
- **Job**: Long-running accepted work executed off the request path.
- **Named volume**: Docker-managed storage that survives container recreation
  unless explicitly removed; `webv-data` mounts at `/var/lib/webv`.
- **Occurrence**: Evidence that a page appeared for a topic, engine, and rank.
- **OpenSERP**: The upstream search and extraction server.
- **Port**: An interface through which application code uses infrastructure.
- **Project**: One portable exploration graph and its settings.
- **Provenance**: Why a topic, relation, or page exists.
- **Recovery journal**: Local unsaved-change data used after an interruption.
- **Read-only root**: A container filesystem that prevents writes outside
  explicit volumes and tmpfs mounts.
- **Runtime bundle**: The executable, first-party shared libraries, dependency
  runtimes, and static assets staged together for one release.
- **Shared library**: Code loaded from a separate binary artifact rather than
  copied into each consumer at link time.
- **Staging**: Copying the executable, shared libraries, dependency runtimes,
  and assets into one disposable directory that mirrors a release bundle.
- **Static vcpkg triplet**: `x64-linux-static`, used to link backend dependencies
  for the Linux image without copying a vcpkg tree into runtime.
- **SSE**: Server-Sent Events used to publish job and project updates.
- **Target**: A platform webv is released for and verified on: the Docker image
  and Windows x64. Native Linux is a development convenience, not a target.
- **Topic**: A query or conceptual branch in the graph.

## Manual Completion Checklist

- [ ] Environment smoke tests pass.
- [ ] vcpkg installs the `x64-windows` manifest.
- [ ] `x64-debug` and `x64-release` configure, build, and test commands pass on
  Windows.
- [ ] `docker compose run --rm --build tests` passes.
- [ ] `WEBV_OPENSERP_BASE_URL` is reachable from where the backend runs.
- [ ] Docker and Compose v2 are available from the selected host shell; on
  Windows, use PowerShell.
- [ ] `docker compose config --quiet` and `docker compose build backend` pass.
- [ ] The Linux image contains `/opt/webv/bin/webv` and
  `/opt/webv/lib/libwebv_core.so`, without `/opt/vcpkg`.
- [ ] The Compose service runs as `10001:10001` with a read-only root and
  `/var/lib/webv` volume.
- [ ] Control pack reviewed.
- [ ] Stage 1 build and health gate passes.
- [ ] Shared-library tests pass in Debug and Release.
- [ ] Stage 2 domain tests pass.
- [ ] Stage 3 fake vertical slice passes.
- [ ] Stage 4 live adapter tests pass.
- [ ] Stage 5 manual rabbit-hole workflow passes.
- [ ] Stage 6 recovery and multi-tab tests pass.
- [ ] Release build passes.
- [ ] Clean staged release bundle starts with all runtime libraries resolved.
- [ ] Container browser acceptance passes after the Stage 1 startup-secret route.
- [ ] Container publication is loopback-only and recovery data survives
  container recreation.
- [ ] Temporary containers are removed; the named volume is retained unless
  deletion is intentional.
- [ ] I can name the owner and test for each major behavior.
- [ ] I can explain the complete request flow without notes.
