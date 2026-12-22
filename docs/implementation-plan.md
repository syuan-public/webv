# Implementation Plan

The plan is intentionally staged. Each stage creates a reviewable artifact and
must pass its gate before the next stage begins.

The executable, checkpoint-based walkthrough is in
[manual/README.md](manual/README.md).

## Stage 0: Contracts

Artifacts:

- Architecture and module boundaries.
- Function-level code flow.
- REST and SSE contract.
- Portable project schema.
- Architecture decisions.
- AI-assisted development rules.

Gate:

- No unresolved schema, API, graph, scoring, or security decision remains.
- The user has reviewed this control pack.

## Stage 1: Build Skeleton

Artifacts:

- CMake project and vcpkg manifest.
- Ninja presets for Windows MSVC and the Docker image, plus Linux GCC and Clang
  presets for development.
- CMake install rules, a Linux x64 Docker/Compose packaging preset, and a Docker
  test stage.
- Explicitly shared `webv_core` target with export and visibility rules.
- Minimal service entry point.
- Local authenticated session.
- `GET /api/health`.
- Automated HTTP and session-boundary tests.

Gate:

- A clean configure, build, and test succeeds on both targets: Windows and
  the Docker `tests` service.
- The build produces the `webv_core` shared-library artifact, and tests use the
  linked target rather than a duplicate static copy.
- The CMake install tree starts without build-tree paths, and the Linux backend
  image builds from that install tree.
- The service binds to loopback and serves a minimal static page.

## Stage 2: Domain Core

Artifacts:

- Project, topic, page, occurrence, edge, provenance, job, and score types.
- Project validation and invariants.
- URL normalization and page identity rules.
- Candidate normalization and deduplication.
- Lexical similarity and drift calculation.
- Unit tests for every pure rule.

Gate:

- Domain code has no HTTP, file, OpenSERP, or browser dependency.
- Google redirect and direct URL tests pass.
- Project validation rejects every documented invariant violation.

## Stage 3: Fake Vertical Slice

Artifacts:

- Project command service.
- Job queue and in-memory job state.
- Fake search provider using recorded OpenSERP fixtures.
- Graph patch creation.
- SSE event publication.
- Project import/export.

Gate:

- A project can be created, expanded, re-rooted, exported, and reopened.
- The browser or a test client can observe ordered SSE completion.
- The workflow uses no live network access.

## Stage 4: OpenSERP Adapter

Artifacts:

- HTTP transport and request builder.
- Response mapper and error mapper.
- Search and extraction ports.
- Recorded contract tests.
- Opt-in live smoke test.

Gate:

- Google, Bing, and DuckDuckGo fixtures pass.
- Partial engine failure and all-engine failure are distinguishable.
- Redirect-only pages are blocked from extraction.
- A live search against a configured OpenSERP instance succeeds.

## Stage 5: Minimal Workbench

Artifacts:

- Workspace shell and project creation.
- Search configuration.
- Topic and result graph.
- Result list, inspector, and drift meter.
- Expansion event handling.
- Re-root interaction.
- On-demand extraction.

Gate:

- One complete rabbit-hole flow works in the browser.
- Pending, completed, and failed expansion states are visible.
- Graph, breadcrumb, and drift update after re-rooting.
- No automatic expansion occurs.

## Stage 6: Persistence And Hardening

Artifacts:

- Multiple project tabs.
- File System Access API with fallback.
- Recovery journal and interrupted-job handling.
- Save/open validation and migrations.
- Density presets and filtering.
- Security and error-path tests.

Gate:

- Plans, decisions, and implementation agree.
- A clean release bundle starts with all shared runtime dependencies resolved
  and makes no use of build-tree paths.
