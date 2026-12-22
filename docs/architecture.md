# Architecture

## Purpose

`webv` supports deliberate topic exploration over OpenSERP search results. The
user starts from an origin topic, expands selected topics, inspects search
results, and re-roots the active view without losing the original exploration
tree.

This document defines system boundaries and invariants. Function-level flow is
documented in [code-flow.md](code-flow.md).

## System Context

```mermaid
flowchart LR
  USER["Local user"] --> WEB["React web UI"]
  WEB -->|"REST commands"| CORE["C++ webv service"]
  CORE -->|"search, extract, health"| SERP["OpenSERP 127.0.0.1:7000"]
  CORE -->|"project files"| JSON["Portable JSON project"]
  CORE -->|"recovery journal"| APP["Local app data"]
  CORE -->|"SSE events"| WEB
```

The service and UI run on the same machine. Native launches bind to a random
loopback port and open the built UI in the default browser.

## Deployment Topologies

The two targets are the Docker image and Windows x64
([ADR 0015](adr/0015-target-platforms.md)). Native Linux builds exist for
development only.

### Native Local Service

```text
browser -> 127.0.0.1:<ephemeral> -> webv process
```

This is the Windows desktop topology. The executable binds to
`127.0.0.1`, establishes an authenticated launch session, and may open the
default browser.

The same source also builds natively on Linux with the GCC or Clang presets, for
editing and debugging. That build does not borrow artifacts from Windows, and
its test results do not stand in for either target.

### Local Backend Container

```text
browser -> 127.0.0.1:7080 -> Docker host publish -> webv container :7080
```

The Linux image binds `0.0.0.0:7080` only inside its isolated network namespace,
runs with `--no-browser`, and is published by Compose to host loopback. The host
port may be changed with `WEBV_PORT`. Publishing to a non-loopback host address
is not supported by the default compose file.

Container startup remains gated by the authenticated launch contract. The
startup secret exchange is not replaced by a fixed container secret or an
unauthenticated launcher route. With `--no-browser` the service prints the
one-time launch URL to standard output
([ADR 0008](adr/0008-session-launch-and-local-hardening.md)).

## Technology

- C++20, CMake, Ninja, and vcpkg for the backend.
- Linux development may consume compatible distro packages through CMake config,
  pkg-config, or the built-in CURL module; vcpkg remains the pinned release and
  container source.
- Docker and Docker Compose for the Linux image, including a `test` stage that
  runs the CTest suite with the image's own toolchain and libraries.
- MSVC for the Windows build. It shares the CTest suite and install rules with
  the image.
- `cpp-httplib` for the local HTTP server.
- `libcurl` for OpenSERP HTTP requests.
- `nlohmann-json` for JSON and SSE payloads.
- `utf8proc` for Unicode-aware text normalization.
- React, Vite, TypeScript, Cytoscape.js, and Vitest for the frontend.
- Playwright for browser-level acceptance tests.

## Library Linkage

- Linkable libraries built in this repository are shared libraries by default.
- `webv_core` is one internal shared library containing API, application, and
  infrastructure code.
- `webv` remains the executable and composition root. Tests link to the same
  `webv_core` target.
- Domain, application, and infrastructure remain source-level module
  boundaries. They are not separate shared libraries in v1.
- Shared targets use explicit `SHARED` linkage, generated export macros, and
  hidden default symbol visibility. The build does not depend on a global
  `BUILD_SHARED_LIBS` switch.
- `webv_core` is not a public SDK and does not promise a stable binary ABI.
- The executable, first-party shared libraries, and required dependency
  runtimes are distributed together as one versioned runtime bundle.
- CMake installs the Linux runtime bundle under `/opt/webv` as
  `bin/webv`, `lib/libwebv_core.so`, and optional `share/webv/web` assets.
- The container build uses the `x64-linux-static` vcpkg triplet so no vcpkg
  installation tree is required at runtime.
- Shared linkage is not a plugin system. `webv` binds to `webv_core` through
  the platform loader at startup and does not discover or hot-swap variants.

## Module Boundaries

```mermaid
flowchart LR
  subgraph EXE["webv executable"]
    MAIN["main.cpp composition root"]
  end
  subgraph CORE["webv_core shared library"]
    API["api"]
    APP["application"]
    DOMAIN["domain"]
    INFRA["infrastructure"]
  end
  MAIN --> API
  MAIN --> INFRA
  API --> APP
  APP --> DOMAIN
  INFRA -. "implements ports" .-> DOMAIN
  WEB["React UI"] -. "REST and SSE" .-> API
```

- `webv_core` packages the C++ source modules. It does not re-export their
  conceptual ownership as one undifferentiated layer.
- `domain` contains project, graph, job, provenance, scoring, and port types.
  It has no dependency on HTTP, files, OpenSERP, or the browser.
- `application` orchestrates use cases through domain ports.
- `infrastructure` implements OpenSERP access, URL identity, JSON storage,
  settings, recovery, and platform integration.
- `api` validates external requests, invokes application services, and maps
  results or errors to public JSON.
- A `research` facade for MCP and LLM integrations is a post-v1 addition. It
  is not part of the v1 module set.
- `web` renders state and sends commands. It does not calculate authoritative
  graph state or drift.

## Runtime Components

- `OpenSerpClient`: builds requests, handles timeouts and retries, and maps
  upstream failures.
- `ResponseMapper`: converts private OpenSERP DTOs into domain search results.
- `ExpansionService`: coordinates candidate, page, graph, and drift stages.
- `JobService`: queues expansions and extractions, handles cancellation, and
  records terminal state.
- `GraphService`: creates topics and pages, merges page identities, adds edges,
  and changes active focus.
- `DriftService`: combines topic-tree depth with lexical similarity.
- `ProjectService`: owns the in-memory project and its mutation strand, and
  builds public snapshots ([ADR 0010](adr/0010-project-mutation-strand.md)).
- `RecoveryJournal`: appends mutation deltas and periodic snapshots until the
  user's save is acknowledged.
- `SseHub`: publishes ordered job and project events.

## Default Search Behavior

- Engines: tiered cascade, main `google`, secondary `bing,duckduckgo`,
  backup `baidu,yandex,ecosia` ([ADR 0011](adr/0011-engine-tiers-and-languages.md)).
- Mode: `balanced`.
- Languages: `["EN"]` after a fresh install; up to 3 per project.
- Extraction size limit: 2 MiB.
- Region: unset unless the user configures one.
- Organic result limit: 10.
- Topic suggestion limit: 5.
- Expansion: user-triggered only.
- Page extraction: user-triggered only.

Engine tiers, languages, region, limits, graph density, and extraction size
are configurable globally and per project. The OpenSERP base URL is
configured at startup through `WEBV_OPENSERP_BASE_URL`.

## Graph Rules

- The original topic is immutable for the lifetime of a project.
- Re-rooting changes only active focus; it never deletes the exploration tree.
- Page identity is global within a project.
- A page can have occurrences from multiple topics and engines.
- Topic suggestions retain provenance and are not expanded automatically.
- The result graph contains organic results. Structured feature content appears
  in topic suggestions or the inspector.
- Manual topic creation and label renaming are allowed; the original search
  text remains stored.

## Drift

The default drift score is:

```text
drift = 100 * (0.6 * hops / (hops + 3) + 0.4 * (1 - similarity))
```

- `hops` is the topic's depth in the `parentTopicId` tree from the immutable
  origin ([ADR 0013](adr/0013-drift-hops-are-tree-depth.md)).
- `similarity` compares the topic with the origin and is produced by the
  `RelevanceScorer` port.
- V1 implements the port with `LexicalScorer` (Unicode tokens plus character
  n-grams).
- The UI displays the score, hop count, and score breakdown.
- Re-rooting does not reset drift.

## Persistence

- One portable JSON document represents one project.
- Multiple projects can be open as workspace tabs.
- Local recovery data is stored under application data and is separate from
  user-selected project files.
- A container supplies application data through `XDG_DATA_HOME=/var/lib/webv`;
  Compose persists that directory in the `webv-data` volume.
- Extracted Markdown is embedded in the portable project; live snapshots omit
  it and the UI reads it per page.
- The open project lives in service memory. Every applied mutation is
  journaled as a delta; the service's own file writes are atomic. There is no
  other server-side project store
  ([ADR 0009](adr/0009-live-project-state-and-recovery.md)).
- First-party code reports failures as values
  ([ADR 0012](adr/0012-error-values.md)).

The canonical data model is defined in
[project-format.md](project-format.md).

## Security

- The service binds only to loopback by default.
- Container images bind `0.0.0.0` only inside the container and publish the port
  to host loopback by default. The internal bind does not broaden the host
  security boundary.
- A random, single-use startup secret (valid 300 seconds) establishes an
  authenticated local session through `/api/session/launch`.
- REST and SSE requests require that session, except `/api/health` and the
  launch route.
- Requests with an unexpected `Host` header are rejected, which blocks DNS
  rebinding. Outbound search-provider calls are unaffected.
- CORS remains same-origin only.
- The API exposes no arbitrary filesystem paths.
- Remote container access remains out of scope. It requires an explicit host,
  authentication, TLS, and network-policy design before it can be enabled.

## Out Of Scope For V1

- Recursive website crawling.
- Automatic topic breadth exploration.
- LLM-generated topics or reports.
- MCP server implementation.
- Multi-user accounts.
- Cloud sync.
