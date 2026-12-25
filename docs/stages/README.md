# webv Learning Manual

This manual teaches the project by building it in small, testable code
checkpoints. It describes the code you should write, the interfaces you should
define, the tests that should fail first, and the evidence required to move on.

It is not a collection of prompts. An AI assistant is optional and appears only
as a review aid after you have made the implementation decisions.

## How To Read It

Read the chapters in order the first time:

1. [Orientation](01-orientation.md)
2. [Environment and smoke tests](02-environment.md)
3. [Learning and implementation workflow](03-workflow.md)
4. [Stage 1: build skeleton](04-stage-1-build-skeleton.md)
5. [Stage 2: domain core](05-stage-2-domain-core.md)
6. [Stage 3: fake vertical slice](06-stage-3-vertical-slice.md)
7. [Stage 4: live OpenSERP adapter](07-stage-4-openserp.md)
8. [Stage 5: minimal workbench](08-stage-5-frontend.md)
9. [Stage 6: persistence and hardening](09-stage-6-persistence.md)
10. [Release and next steps](10-release-and-next-steps.md)
11. [Appendices](appendices.md)

Each stage depends on evidence from the previous stage. Do not start a later
stage because its code looks more familiar.

Stage 1 establishes the binary layout used throughout the project: `webv_core`
is an internal shared library, `webv` is the thin composition-root executable,
and both are tested from the same build target. Shared linkage does not imply a
plugin or a stable ABI.

## Current Starting Point

The accepted control pack describes:

- Stage 1 is in progress: the shared-library build skeleton (`src/core`,
  `src/main.cpp`, `tests/build`) exists, and the service parses its CLI options,
  serves `GET /api/health` and a development page, and signs a browser in with
  the startup secret. No graph, OpenSERP, or frontend application yet.
- No durable test fixtures yet.
- A minimal build workspace with a root `Dockerfile`,
  `docker-compose.yml`, `.dockerignore`, and the
  `docker-linux-x64-release` preset.
- A Linux x64 backend image build/install path that is testable now. A browser
  can sign in to the container, but the image has no web interface yet.
- Two targets, the Docker image and Windows x64. The Compose `tests` service
  runs the suite for the first, the `x64-debug` preset for the second.
- Optional native Linux presets for editing without Docker.
- A Git repository with an initial commit.
- A running OpenSERP container named `serp`.

This is intentional. Stage 1 grows the build skeleton into the first accepted
targets, source files, and tests. The manual does not ask you to scaffold future
directories.

## What Each Checkpoint Gives You

Every implementation checkpoint has some or all of these sections:

- **Behavior**: the observable result.
- **Files and symbols**: where the code belongs and what it is called.
- **Code steps**: the order in which to write the code.
- **Test contract**: the smallest test that proves the behavior.
- **Commands**: the checks to run.
- **Gate**: what must be true before continuing.

When a signature is shown, treat it as a design sketch. Adjust names only when
the surrounding code establishes a better local convention. Do not change the
public API, project schema, graph invariants, or drift formula without approval.

## The Learning Rule

For every checkpoint, follow this sequence:

1. Read the behavior and the source-of-truth contract.
2. Write down the input, output, owner, and failure cases.
3. Identify the exact files and symbols to add or change.
4. Write the smallest failing test.
5. Implement the minimum code that makes it pass.
6. Run the focused test and inspect the failure messages.
7. Run the relevant broader suite.
8. Read the complete diff for boundary violations.
9. Explain the result in one paragraph.
10. Commit the checkpoint.

If you cannot explain why a function exists or which layer owns a decision, the
checkpoint is not finished.

## How To Turn A Requirement Into Code

Use the same decomposition for every checkpoint:

1. **Input**: Which request, command, or value enters the system?
2. **Validation**: Which rule rejects malformed input before work begins?
3. **Owner**: Which layer is allowed to make the domain decision?
4. **Pure rule**: Which part can be implemented without network, files, time,
   or mutable global state?
5. **Port**: Which outside dependency must be injected behind an interface?
6. **Side effect**: Which function writes, publishes, persists, or calls HTTP?
7. **Output**: Which public type or JSON shape leaves the layer?
8. **Failure**: Which state is returned, and what must remain unchanged?
9. **Evidence**: Which test would fail if the rule regressed?

For example, page identity is not implemented as a single call that parses a
URL, updates a page, and emits an event. It separates URL parsing, tracking
parameter removal, identity key creation, fallback handling, and graph upsert.

## Stage Map

| Stage | User-visible result | Main code focus | Gate |
| --- | --- | --- | --- |
| 1 | A local C++ service, health route, passing tests on Windows and in Docker, and verified backend image install tree | CMake target, CLI, HTTP boundary, session middleware, Windows presets, Docker test and install path | Clean build and health test on Windows; Docker `tests` service; image build/install checks |
| 2 | Tested domain invariants | Strong IDs, project model, URL identity, candidates, scoring, validation | No I/O in domain tests |
| 3 | Fake end-to-end exploration | Ports, commands, jobs, graph patches, SSE, import/export | Search-to-project workflow with no live network |
| 4 | Live OpenSERP integration | Request builder, transport, private DTOs, mapping, partial failures, host/Compose addressing | Recorded and live contract tests |
| 5 | First browser workbench | Typed API client, reducers/controllers, Cytoscape rendering, SSE handling | Complete rabbit-hole flow |
| 6 | Save, recover, and harden | Multi-tab state, file adapters, recovery journal, migration, security, container volume | Restart, multi-tab, and container persistence acceptance |
| Release | Windows bundle and Linux backend image | Install tree, static assets, non-root/read-only runtime, loopback publication | Build/install now; browser runtime after Stage 1 |

## Evidence Folder

Use the learning journal in
[appendices.md](appendices.md#learning-journal-template) for every checkpoint.
Do not use `work/` as the journal because it is cleared after tasks.
Record the target (Windows or Docker), host OS, and shell. A checkpoint needs
evidence from both targets; a native Linux run is not evidence for either.

Commit checkpoints locally. A checkpoint commit should include:

- The smallest behavior change.
- Its tests.
- Any contract or manual update.
- The journal entry kept separately in your notes.

## Definition Of Success

At the end of the manual, you should be able to:

- Explain every module boundary in the C++ service.
- Name the function that owns each graph, identity, scoring, persistence, and
  event decision.
- Trace an expansion request from React to OpenSERP and back through SSE.
- Add a new engine without changing graph logic.
- Add a new project-file field with a migration and tests.
- Review a generated diff and reject scope expansion.
- Start the app, run the complete rabbit-hole workflow, save it, reopen it,
  and recover an interrupted session.
- Build the backend image, verify its install tree, and confirm non-root,
  read-only, loopback-only, and persistent-volume behavior.
- Run the test suite on both targets: natively on Windows and through the
  Compose `tests` service.
