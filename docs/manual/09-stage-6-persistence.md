# Stage 6: Persistence And Hardening

## Outcome

Make the workbench safe for repeated local use:

- Multiple open project tabs.
- Portable project open and save.
- Local recovery of unsaved work.
- Cancellation and interrupted-job handling.
- Schema migration.
- Graph density controls.
- Security and restart acceptance tests.

The implementation must preserve the separation between a user-selected project
file and the local recovery journal.

## Source Layout

Add:

```text
src/domain/persistence/
  journal_entry.hpp
  schema_migration.hpp

src/application/
  recovery_service.hpp
  recovery_service.cpp
  project_session_store.hpp
  project_session_store.cpp

src/infrastructure/persistence/
  atomic_file_writer.hpp
  atomic_file_writer.cpp
  recovery_journal.hpp
  recovery_journal.cpp
  project_schema_migrator.hpp
  project_schema_migrator.cpp

web/src/controllers/
  project-file-controller.ts

web/src/persistence/
  file-access-adapter.ts
  project-import-result.ts

web/src/state/
  project-session-store.ts
```

Filesystem access stays in C++ or the browser file adapter. Domain and pure
application reducers do not directly open paths.

## Checkpoint 6.1: Portable Save, Save As, And Open

### Code To Write

Backend responsibilities:

- `ProjectService.exportSnapshot()` returns a validated portable document.
- `ProjectImporter.parse()` performs strict JSON parsing and migration.
- `SchemaMigrator.migrate()` applies one explicit step per version.
- `ProjectService.openTab()` creates an isolated project session.

Frontend responsibilities:

- `ProjectFileController.open()` reads a file or upload and calls import.
- `ProjectFileController.save()` serializes through the API, writes the
  selected browser file handle, and then calls
  `POST /api/projects/{projectId}/saved` with the saved revision
  ([ADR 0009](../adr/0009-live-project-state-and-recovery.md)).

Use a browser adapter because File System Access support varies:

```ts
interface FileAccessAdapter {
  openJson(): Promise<{ name: string; text: string }>;
  saveJson(name: string, text: string): Promise<void>;
  saveJsonAs(name: string, text: string): Promise<void>;
}
```

When File System Access is unavailable:

- `Open` uses an upload control.
- `Save As` downloads one JSON file.
- The UI clearly states that direct file writing is unavailable.

### Code Steps

1. Validate the current project before export.
2. Serialize through the contract writer.
3. Write user-selected files through the File System Access writable stream,
   which commits only on `close()`, or through the download fallback. Only
   after the write resolves, acknowledge the saved revision to the service.
4. Do not write recovery journals to the user-selected project path.
5. Import through strict parse, migration, and validation.
6. Reject unsupported future schema versions.
7. Mark the new session clean only after a successful open.

### Test Contract

1. Create and expand a project.
2. Save it.
3. Reload the browser.
4. Open the saved file.
5. Compare graph, provenance, extracted content, active path, settings, and
   origin.
6. Verify the opened project is not marked dirty.

Additional tests:

- Invalid JSON is rejected with a public import error.
- A future schema version returns `schema_unsupported`.
- A malformed reference prevents opening.
- A write that fails before `close()` leaves the previous file intact and sends
  no save acknowledgement.

## Checkpoint 6.2: Multiple Project Tabs

### Code To Write

Create a session store keyed by project ID:

```ts
interface ProjectSession {
  projectId: ProjectId;
  snapshot: ProjectSnapshot;
  dirty: boolean;
  fileHandle?: FileSystemFileHandle;
  selection: SelectionState;
  viewport: ViewportState;
}

class ProjectSessionStore {
  add(session: ProjectSession): void;
  get(projectId: ProjectId): ProjectSession | undefined;
  applyEvent(event: ProjectEvent): void;
  close(projectId: ProjectId): Promise<CloseDecision>;
}
```

SSE events route by `projectId`. A job or event for project A must not mutate
project B.

### Code Steps

1. Store project state by opaque project ID.
2. Keep revision inside each session.
3. Add one active tab selection separate from project data.
4. Route every event through `ProjectSessionStore.applyEvent`.
5. Ignore duplicate event IDs per project.
6. Preserve viewport and selection when switching tabs when possible.
7. Prompt before closing a dirty session.
8. Do not close the server project just because the browser tab is hidden.

### Test Contract

- Run an expansion in project A.
- Start an expansion in project B while A is running.
- Confirm events and jobs remain isolated.
- Confirm revision sequences are independent.
- Close a dirty tab and observe the prompt.
- Switch tabs and confirm graph viewport and selection are retained.
- Save both and reopen both.

## Checkpoint 6.3: Recovery Journal

### Code To Write

Define a bounded journal record:

```cpp
struct RecoveryDelta {
    ProjectId projectId;
    std::uint64_t projectRevision;
    ProjectPatch patch;             // the applied mutation, not a full snapshot
    std::chrono::system_clock::time_point writtenAt;
};

class RecoveryJournal {
  public:
    Result<void, PersistenceError> append(const RecoveryDelta& delta);
    Result<void, PersistenceError> writeSnapshot(
            const ProjectSnapshot& snapshot);
    Result<std::optional<ProjectSnapshot>, PersistenceError> restore(
            const ProjectId& projectId) const;
    Result<void, PersistenceError> compact(const ProjectId& projectId,
                                           std::uint64_t savedRevision);
};
```

Appends must be idempotent for a project revision. After 200 deltas, and after
each acknowledged save, write one full snapshot through a temporary file and
rename, then discard older deltas. Restore loads the latest snapshot and
replays later deltas.

### Code Steps

1. Journal a committed graph mutation before it becomes externally visible.
2. Include the project revision in every entry.
3. Ignore or replace an entry with the same revision rather than duplicating it.
4. On startup, load the latest valid entry per project.
5. Mark jobs that were running as `interrupted`.
6. Restore the project as dirty.
7. Compact recovery only when `POST /api/projects/{projectId}/saved`
   acknowledges a successful write.

### Test Contract

1. Create a project and complete an expansion.
2. Do not save.
3. Stop the backend while a second expansion is running.
4. Restart the backend.
5. Confirm the committed graph returns.
6. Confirm the interrupted job is `interrupted`.
7. Confirm the project is still dirty.
8. Save and clear recovery only after a successful write.
9. Simulate a failed save and confirm recovery remains.

## Checkpoint 6.4: Implementation Review Before Hardening

Inspect the implementation against [code-flow.md](../code-flow.md):

- `ExpansionService.execute()` is orchestration only.
- JSON parsing is in infrastructure.
- Page identity is isolated.
- Candidate merging is isolated.
- Graph mutation is in `GraphService`.
- Drift arithmetic is in `DriftService`.
- Recovery writes are in `RecoveryJournal`.
- SSE publication is in `SseHub`.
- React reducers apply server patches but do not create authoritative graph
  rules.

If a method combines several of these, split it before adding more behavior.
This checkpoint is a refactor gate, not a feature checkpoint.

## Checkpoint 6.5: Graph Density And Performance

### Code To Write

Create explicit presets:

```ts
type GraphDensity = 'compact' | 'balanced' | 'extended';

interface GraphDensityPreset {
  maxTopics: number;
  maxPages: number;
  warning?: string;
}
```

Suggested values:

- Compact: 100 topics, 500 pages.
- Balanced: 500 topics, 2500 pages.
- Extended: 1500 topics, 7500 pages.

The extended preset requires a warning before selection. Hiding a node through
filtering must not delete it from project data.

### Performance Test

- Create or import a graph near each preset limit.
- Confirm selection, pan, zoom, filtering, and re-root remain usable.
- Confirm the extended warning appears before confirmation.
- Confirm hidden nodes remain available through filtering.
- Measure render and patch-application time before changing libraries.

## Checkpoint 6.6: Security And Input Hardening

### Code To Write

Add or verify:

- Session middleware on every REST route except `/api/health`.
- Session middleware on `/events`.
- Loopback-only bind.
- Static resource root normalization.
- Request size limits.
- Strict JSON parsing.
- Schema version rejection.
- Public error mapping that does not leak paths, stack traces, cookies, or
  upstream response bodies.
- Redaction in logs.

### Commands

On Windows PowerShell:

```powershell
Get-NetTCPConnection -LocalPort 7311 -ErrorAction SilentlyContinue |
    Select-Object LocalAddress,LocalPort,State,OwningProcess
```

On Linux:

```bash
ss -ltnp | grep ':7311'
```

Expected local address:

```text
127.0.0.1
```

### Security Test Contract

- No API route accepts arbitrary filesystem paths.
- Static requests cannot escape the configured resource root.
- Protected REST routes return `401` without the cookie.
- SSE returns `401` without the cookie.
- `/api/health` contains no repository, filesystem, environment, or secret
  data.
- Logs redact cookies, startup secrets, tokens, and extracted content.
- Import rejects unsupported versions and malformed references.
- Oversized requests fail predictably.
- Error responses do not expose private DTOs or stack traces.

## Checkpoint 6.7: Container Persistence And OpenSERP Addressing

The root `Dockerfile`, `docker-compose.yml`, and `.dockerignore` define the
backend container contract. Before the service runtime exists, verify only the
Compose model and image build. Run the same `docker compose` commands from
PowerShell or a Linux shell when Docker is available:

```powershell
docker compose config --quiet
docker compose build backend
```

The rendered Compose configuration must contain:

- `read_only: true` for the backend service.
- A named volume mounted at `/var/lib/webv`.
- `XDG_DATA_HOME=/var/lib/webv`.
- `WEBV_OPENSERP_BASE_URL` defaulting to
  `http://host.docker.internal:7000`.
- Port publication `127.0.0.1:${WEBV_PORT:-7080}:7080`.

After Stage 1 establishes the startup-secret route, run the service checks:

```powershell
docker compose up -d backend
docker compose ps backend
$containerId = docker compose ps --all --quiet backend
docker inspect $containerId --format '{{.Config.User}} {{.HostConfig.ReadonlyRootfs}}'
docker inspect $containerId --format '{{range .Mounts}}{{println .Type .Name .Destination}}{{end}}'
docker compose exec backend sh -lc 'printf "XDG_DATA_HOME=%s\n" "$XDG_DATA_HOME"; printf "OpenSERP=%s\n" "$WEBV_OPENSERP_BASE_URL"'
Get-NetTCPConnection -LocalPort 7080 -State Listen -ErrorAction SilentlyContinue |
    Select-Object LocalAddress,LocalPort,State,OwningProcess
```

The Linux shell equivalent for inspection and the listener check is:

```bash
container_id=$(docker compose ps --all --quiet backend)
docker inspect "$container_id" --format '{{.Config.User}} {{.HostConfig.ReadonlyRootfs}}'
docker inspect "$container_id" --format '{{range .Mounts}}{{println .Type .Name .Destination}}{{end}}'
docker compose exec backend sh -lc 'printf "XDG_DATA_HOME=%s\n" "$XDG_DATA_HOME"; printf "OpenSERP=%s\n" "$WEBV_OPENSERP_BASE_URL"'
ss -ltn 'sport = :7080'
```

Expected:

- Runtime user is `10001:10001`; `ReadonlyRootfs` is `true`.
- A Docker volume is mounted at `/var/lib/webv`.
- `XDG_DATA_HOME` is `/var/lib/webv`.
- The default OpenSERP value is `http://host.docker.internal:7000`.
- The listener on the host is `127.0.0.1`, not `0.0.0.0`.

To prove persistence, create or recover project data, then recreate the
container without deleting the volume:

```powershell
docker compose stop backend
docker compose up -d backend
docker compose down
docker compose up -d backend
```

The project and recovery data must survive the container replacement. Use
`docker compose down --volumes` only as an explicit cleanup that deletes the
`webv-data` volume; do not use it between persistence checks.

From a Windows host with OpenSERP on that host:

```powershell
Invoke-RestMethod -Uri 'http://127.0.0.1:7000/health' -TimeoutSec 15
```

From Linux, use the URL that is reachable from that host:

```bash
curl --fail --silent --show-error "${WEBV_OPENSERP_BASE_URL:-http://127.0.0.1:7000}/health"
```

The default Compose container reaches an OpenSERP server on its Docker host
through `host.docker.internal:7000`. A remote Linux host cannot use
`127.0.0.1:7000` to reach OpenSERP on another machine; run OpenSERP locally or
set a reachable `WEBV_OPENSERP_BASE_URL`. Do not set the container value to
`127.0.0.1:7000` unless OpenSERP is running inside that backend container.
Container publication is host-loopback only and does not imply TLS or remote
access.

## Checkpoint 6.8: Full Acceptance

Run a clean end-to-end flow:

1. Start OpenSERP.
2. Start the release backend.
3. Create a project.
4. Expand the origin.
5. Re-root a suggestion.
6. Inspect drift.
7. Extract a direct result.
8. Save the project.
9. Create a second project tab.
10. Expand the second project.
11. Close both without saving and test the dirty-project prompt.
12. Reopen the first saved project.
13. Restart the backend and test recovery of unsaved work.

Record:

- Backend and frontend versions.
- OpenSERP version.
- Host OS, shell, and whether the run was native, Docker, local, or remote.
- Project size after save.
- Warnings and failed engines.
- Recovery result.

## Stage 6 Review

Check for:

- User file writes and recovery writes sharing a path.
- A recovery journal that keeps growing without a bound.
- Cross-project events routed by active tab instead of `projectId`.
- Dirty state cleared before a successful write.
- Imported project fields trusted without validation.
- Static resource path traversal.
- Duplicate or replayed events mutating graph state twice.
- Density filtering deleting hidden graph data.
- Recovery data written outside the `/var/lib/webv` volume.
- Container OpenSERP configured with a container-local loopback address.
- A non-loopback host publication added to Compose.

## Gate

- Save, open, and recovery tests pass.
- Multiple projects remain isolated.
- Interrupted jobs become visible failures.
- Schema migration and rejection are tested.
- Graph presets do not lose data.
- Security checks pass.
- Container configuration, storage, and OpenSERP addressing checks pass.
- Native Linux Debug and Release configure/build/test checks pass when Linux is
  used as a development host.
- Remote Linux OpenSERP uses a reachable `WEBV_OPENSERP_BASE_URL`, not another
  machine's loopback address.
- The complete acceptance flow succeeds.
