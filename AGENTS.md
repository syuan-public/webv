# Project Working Rules

These rules apply to every contributor, including AI coding agents.

## Current Phase

- The project is in the design and control phase.
- Do not scaffold application code unless the user explicitly requests the
  next implementation stage.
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
2. Write or update tests before implementation when practical.
3. Modify only files required by the task.
4. Preserve unrelated working-tree changes.
5. Stop and ask for approval if a non-negotiable boundary must change.

After editing, an AI agent must:

1. Run the relevant build and tests.
2. Report changed files, verification results, and remaining risks.
3. Review the diff for accidental scope expansion.
4. Update the relevant contract document if behavior intentionally changed.
5. Explain the implemented concept and evidence in learning-manual terms when
   the change completes a manual checkpoint.

## Verification

- Use the matching platform preset for verification:
  `ctest --preset x64-debug --output-on-failure` on Windows and
  `ctest --preset linux-x64-gcc-debug --output-on-failure` on Linux.
- Do not treat Visual Studio or Windows artifacts as prerequisites for Linux
  builds, tests, or container validation.
- Run the CMake install smoke test whenever target or install rules change.
- Build and validate the Linux backend container when Docker inputs or runtime
  dependencies change: `docker compose config --quiet` followed by
  `docker compose build backend`.
- Contract tests use the fixtures in `tests/fixtures/openserp`.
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
