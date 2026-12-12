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

### Native Local Service

```text
browser -> 127.0.0.1:<ephemeral> -> webv process
```

This is the default development and desktop topology. The executable binds to
`127.0.0.1`, establishes an authenticated launch session, and may open the
default browser.

The same source builds natively on remote Linux with the GCC or Clang presets.
Remote development runs CTest on the Linux host; it does not borrow build or
test artifacts from Windows.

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
unauthenticated launcher route.

## Technology

- C++20, CMake, Ninja, and vcpkg for the backend.
- Linux development may consume compatible distro packages through CMake config,
  pkg-config, or the built-in CURL module; vcpkg remains the pinned release and
  container source.
- Windows MSVC and Linux GCC/Clang toolchains share the same CTest and install
  contracts.
- Docker and Docker Compose for the Linux backend container workflow.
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
    RESEARCH["research facade"]
  end
  MAIN --> API
  MAIN --> INFRA
  API --> APP
  APP --> DOMAIN
  INFRA -. "implements ports" .-> DOMAIN
  RESEARCH --> APP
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
- `research` exposes stable operations for future MCP and LLM integrations. It
  does not alter graph rules.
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
- `DriftService`: combines navigation depth with lexical similarity.
- `ProjectService`: serializes project mutations and builds public snapshots.
- `RecoveryJournal`: records changes before a user-selected file save.
- `SseHub`: publishes ordered job and project events.

## Default Search Behavior

- Engines: balanced `google,bing,duckduckgo`.
- Language: `EN`.
- Region: unset unless the user configures one.
- Organic result limit: 10.
- Topic suggestion limit: 5.
- Expansion: user-triggered only.
- Page extraction: user-triggered only.

Engines, locale, limits, graph density, and OpenSERP base URL are configurable.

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

- `hops` is navigation depth from the immutable origin topic.
- `similarity` is produced by the `RelevanceScorer` port.
- V1 uses Unicode tokens plus character n-grams through `LexicalScorer`.
- The UI displays the score, hop count, and score breakdown.
- Re-rooting does not reset drift.

## Persistence

- One portable JSON document represents one project.
- Multiple projects can be open as workspace tabs.
- Local recovery data is stored under application data and is separate from
  user-selected project files.
- A container supplies application data through `XDG_DATA_HOME=/var/lib/webv`;
  Compose persists that directory in the `webv-data` volume.
- Extracted Markdown is embedded in the project.
- Successful mutations are journaled; all writes are atomic.

The canonical data model is defined in
[project-format.md](project-format.md).

## Security

- The service binds only to loopback by default.
- Container images bind `0.0.0.0` only inside the container and publish the port
  to host loopback by default. The internal bind does not broaden the host
  security boundary.
- A random startup secret establishes an authenticated local session.
- REST and SSE requests require that session, except the read-only
  `/api/health` route.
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
