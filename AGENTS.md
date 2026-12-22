# Project Working Rules

These rules apply to every contributor, including AI coding agents.

## Current Phase

- Stage 0 (contracts) is accepted. Stage 1 (build skeleton) is approved and in
  progress; its code under `src/core`, `src/main.cpp`, and `tests/build` is
  intentional.
- Do not scaffold code for Stage 2 or later unless the user explicitly
  requests that implementation stage.
- Do not create empty directory trees for future features. Add directories
  when they contain real code, tests, or assets.
- The documents in `docs/` are the source of truth for architecture and public
  contracts.
- Keep `docs/manual/` synchronized when a workflow, command, checkpoint, or
  acceptance condition changes.

## Non-Negotiable Boundaries

- The C++ service owns OpenSERP communication, graph mutation, scoring,
  persistence, jobs, and SSE.
- The React application owns presentation and interaction. It must not
  reproduce graph rules or parse OpenSERP responses.
- OpenSERP DTOs remain private to `infrastructure/openserp`.
- Public API types and portable project schemas are versioned contracts.
- Do not change dependencies, public endpoints, data schemas, graph
  invariants, or drift semantics without explicit user approval.
- Do not add recursive crawling, LLM inference, or MCP implementation in v1.
- Topic expansion is user-triggered. Do not add background breadth crawling.

## Function Design

- Prefer one responsibility per function.
- Application orchestration methods should normally remain around 20-35 lines.
- Pure domain and normalization functions should be shorter and should not
  perform network, file, or database I/O.
- A method should have one external side effect where practical.
- Keep request parsing, response mapping, URL canonicalization, graph mutation,
  scoring, persistence, and event publication in separate methods.
- Do not create "mega-functions" that fetch, transform, validate, persist, and
  publish in one body.
- Avoid unrelated refactors while implementing a scoped task.

## AI-Assisted Workflow

Before editing, an AI agent must:

1. Read the relevant documents and tests.
2. State the intended behavior and acceptance criteria.
3. List the files it expects to modify.
4. Identify any contract, dependency, or schema decision that is not settled.

During editing, an AI agent must:

1. Work on one narrow task at a time.
2. Get tests written or updated before implementation when practical. For 
   domain rules, including URL and page identity,
   test-first is required: see the test fail for the intended reason before
   writing the implementation.
3. Do not change, delete, skip, or weaken an existing test without explicit
   user approval. State which test and why when asking.
4. Modify only files required by the task.
5. Preserve unrelated working-tree changes.
6. Stop and ask for approval if a non-negotiable boundary must change.

After editing, an AI agent must:

1. Run the relevant build and tests.
2. Report changed files, verification results, and remaining risks.
3. Review the diff for accidental scope expansion.
4. Update the relevant contract document if behavior intentionally changed.
5. Explain the implemented concept and evidence in learning-manual terms when
   the change completes a manual checkpoint.

## Verification

- The targets are the Docker image and Windows x64
  (`docs/adr/0015-target-platforms.md`). Verify a change on both:
  - Docker, from any host: `docker compose run --rm --build tests`.
  - Windows: `ctest --preset x64-debug --output-on-failure`.
- `ctest --preset linux-x64-gcc-debug --output-on-failure` on a Linux host is a
  quick check while editing. It does not count as verification of a target.
- When a target cannot be run from the current host, say so in the report and
  leave it as a remaining check. Typically this is Windows.
- GitHub Actions (`.github/workflows/ci.yml`) checks every push on both targets,
  with formatting, static analysis, and sanitizers. A green run counts as
  verification of both targets for that commit.
- Before pushing C++, CMake, or shell changes, run
  `docker compose run --rm --build analysis`. Run
  `docker compose run --rm --build sanitizers` when memory or threads are
  involved.
- Fix an analyzer finding. Suppress only a false positive, for one check at one
  line, with the reason next to it.
- Write tests to run on both targets. Limit a test to one platform only when it
  checks something that exists only there, and say why next to the condition.
- Do not treat Visual Studio or Windows artifacts as prerequisites for
  container validation.
- Run the CMake install smoke test whenever target or install rules change.
- Build and validate the Linux backend container when Docker inputs or runtime
  dependencies change: `docker compose config --quiet` followed by
  `docker compose build backend`. The `webv.build.container_*` tests check the
  built image; they run from a host with CMake and the Docker CLI, not inside
  the `tests` container.
- Contract tests use the fixtures in `tests/fixtures/openserp`. That directory
  is created in Stage 4 with the first recorded OpenSERP responses.
- A live OpenSERP smoke test is opt-in and uses a configurable base URL.
- Do not claim a check passed unless it was executed.

## Temporary Files

- Use `work/` for scratch files and disposable test homes.
- Remove scratch files, generated intermediate files, and disposable caches
  when the task is finished.
- Do not delete user-authored project files, portable JSON exports, or durable
  test fixtures.

## Security

- Bind the local service to loopback by default.
- Publish the backend container to host loopback only by default. `0.0.0.0` is
  permitted only as the bind address inside the container network namespace.
- Require an authenticated local session for REST and SSE requests.
- Keep container recovery data in the `webv-data` volume through
  `XDG_DATA_HOME=/var/lib/webv`; do not write application data into the image.
- Do not expose the service to the network by default.
- Do not place secrets in project files, fixtures, logs, or frontend bundles.

## Agent skills

### Issue tracker

Issues and specs live in GitHub Issues for `syuan-public/webv`, managed with the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

The five default labels: `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
