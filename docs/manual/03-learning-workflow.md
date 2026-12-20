# Chapter 3: Learning And Implementation Workflow

## Goal

Learn how to turn one documented behavior into a small C++ or TypeScript change
that is testable, reviewable, and owned by the correct module.

## The Unit Of Work

One checkpoint should contain:

- One behavior.
- One public interface change at most.
- One test group.
- One small diff.
- One possible local commit.

"Create the backend" and "build the UI" are not checkpoints. "Return a stable
health payload from an ephemeral loopback port" and "apply one graph patch to
one open project" are checkpoints.

## Step 1: Express The Behavior

Write a short implementation note before touching code:

```text
Input:
Owner:
Pure rule:
External side effect:
Output:
Failure:
Acceptance:
```

Example for health:

```text
Input: GET /api/health
Owner: API boundary
Pure rule: Build the documented health fields
External side effect: None
Output: 200 application/json
Failure: Server startup fails before listening
Acceptance: Port 0 works; no browser opens in the test
```

If the note contains two independent behaviors, split the checkpoint.

## Step 2: Choose The Module

Use the boundaries in [architecture.md](../architecture.md):

- `domain`: pure project, graph, candidate, identity, scoring, job, and port
  types.
- `application`: use-case orchestration.
- `infrastructure`: HTTP transport, OpenSERP DTOs, URL parsing, files, atomic
  writes, platform integration.
- `api`: request parsing, authentication, mapping, status codes, SSE transport.
- `web`: presentation, interaction, typed API calls, local view state.

`webv_core` does not add a sixth conceptual module. It packages the C++
`api`, `application`, `domain`, and `infrastructure` source modules into one
binary artifact. Keep their ownership rules separate even though they ship
together.

Ask one question at each boundary:

1. Does this code need I/O? If yes, it is not domain code.
2. Does this code coordinate more than one port? If yes, it is probably an
   application service.
3. Does this code know an external wire format? If yes, it belongs in
   infrastructure.
4. Does this code translate transport data into a command or public response?
   If yes, it belongs in `api`.
5. Does this code decide graph truth? If yes, it belongs in the C++ service,
   never in React.

## Step 3: Define The Data Crossing The Boundary

Prefer explicit types over loosely related parameters.

For an application boundary:

```cpp
struct ExpandTopicCommand {
    ProjectId projectId;
    TopicId topicId;
    SearchSettings settings;
    std::uint64_t expectedProjectRevision;
};
```

For an HTTP response:

```cpp
struct QueuedJobResponse {
    JobId jobId;
    ProjectId projectId;
    TopicId topicId;
    JobStatus status;
};
```

For a port:

```cpp
class SearchProvider {
  public:
    virtual ~SearchProvider() = default;
    virtual Result<SearchBatch, SearchError> search(
            const SearchRequest& request) = 0;
};
```

Keep transport DTOs out of these types. An OpenSERP JSON field may become a
domain value inside `ResponseMapper`, but it must not leak into
`ExpansionService`.

## Step 4: Separate Pure Rules From Effects

A pure function is easier to prove and reuse. Examples:

```cpp
std::optional<PageKey> resolveDirectPageKey(std::string_view url);
DriftScore computeDrift(int hops, double similarity);
std::vector<TopicCandidate> mergeCandidates(
        std::span<const TopicCandidate> features,
        std::span<const TopicCandidate> titles);
```

An external effect needs a clear owner:

```cpp
class PageExtractor {
  public:
    virtual Result<ExtractedPage, ExtractionError> extract(
            const ExtractionRequest& request) = 0;
};

class SseHub {
  public:
    void publish(ProjectEvent event);
};
```

Do not hide a network call inside a "normalizer" or a filesystem write inside a
graph validator.

## Step 5: Write The Test Contract

For a pure rule, name cases by behavior:

```text
PageKeyResolverTest.RemovesFragment
PageKeyResolverTest.RemovesTrackingParameters
PageKeyResolverTest.PreservesMeaningfulQuery
PageKeyResolverTest.MarksGoogleRedirectAsFallback
```

For orchestration, test the sequence and atomicity:

```text
ExpansionServiceTest.QueuesWithoutCallingProvider
ExpansionServiceTest.AppliesNoMutationWhenAllEnginesFail
ExpansionServiceTest.RecordsWarningsWhenOneEngineFails
```

For the frontend, test state transitions before visuals:

```text
graphPatchReducerTest.AppliesCompletedExpansion
workspaceTest.MarksProjectDirtyAfterPatch
expansionControllerTest.AddsPendingTopicBeforeRequest
```

Use snapshots only for stable, small presentation output. Do not snapshot large
graph structures that hide which invariant changed.

## Step 6: Run Red, Green, Refactor

1. Add the failing test.
2. Run only that test.
3. Read the failure. Confirm it fails for the intended reason.
4. Add the smallest production change.
5. Run the focused test.
6. Run the relevant neighboring suite.
7. Refactor only after both pass.

For domain rules, including URL and page identity, this order is required, not
optional. Take expected values from the documented contract, not from the
current output of the code.

Use the preset for the host that owns the build:

```powershell
# Windows PowerShell
ctest --preset x64-debug --output-on-failure -R "webv.SharedLibraryBuild"
```

```bash
# Linux or remote Linux
ctest --preset linux-x64-gcc-debug --output-on-failure -R "webv.SharedLibraryBuild"
```

Run the full suite after the focused case:

```powershell
ctest --preset x64-debug --output-on-failure
```

```bash
ctest --preset linux-x64-gcc-debug --output-on-failure
```

The remote Linux host may be a different machine and filesystem. Build and test
there from a Linux checkout; do not reuse Windows `out/`, `vcpkg_installed/`, or
test binaries.

## Step 7: Inspect The Diff As A Designer

Read in this order:

1. `git diff --stat`
2. New public interfaces and schema fields.
3. Tests.
4. Production implementation.
5. Error and cancellation paths.
6. Build and dependency changes.

Ask:

1. Which module owns the new decision?
2. Is any rule implemented twice?
3. Did a transport type enter the application layer?
4. Does this function perform more than one external effect?
5. Could this be a pure function instead?
6. Which test would fail if the behavior regressed?
7. Did the diff change a contract to make implementation easier?
8. Is an error represented explicitly?
9. Is an assumed default documented?
10. Can the checkpoint be explained without reading the code line by line?

## Step 8: Build The Explain-Back

After the checkpoint, fill this in:

```text
Input:
Owner:
Main function:
Output:
Failure state:
Test:
What I learned:
What remains uncertain:
```

If a field is empty, use the next work block to understand the code. Do not add
more features to compensate.

## When To Use An AI Assistant

You write the tests. When a task needs one, the assistant teaches you through it
and reviews your work, as described under Teaching Tests in
[AGENTS.md](../../AGENTS.md).

AI review is useful after you have a plan, a test, or a diff:

- Ask for a layer-ownership critique.
- Ask it to identify missing failure tests.
- Ask for a line-by-line explanation of a function you wrote.
- Ask it to review the diff without editing.

Give it the exact checkpoint, files, constraints, and verification command. A
request for help should not replace your own acceptance criteria.

An AI assistant must not change, delete, skip, or weaken an existing test without
your explicit approval. Treat an edit to a test as a change to the specification:
ask which behavior changed and why before accepting it.

## When To Slow Down

Write or lead the design personally for:

- Shared-library boundaries and exported symbols.
- Project and graph data structures.
- Schema changes.
- Page identity.
- Re-root behavior.
- Drift scoring.
- Error and retry semantics.
- SSE ordering.
- Authentication.

These decisions affect many files and are expensive to reverse.

## Gate

You are ready for Stage 1 when you can:

- State one checkpoint's input, owner, output, and failure.
- Name the files and symbols you expect to create.
- Write a failing test before production code.
- Run the focused test yourself.
- Explain the resulting behavior and boundary.
