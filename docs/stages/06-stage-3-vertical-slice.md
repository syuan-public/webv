# Stage 3: Fake Vertical Slice

## Outcome

Implement the complete expansion workflow without contacting OpenSERP:

```text
create project
  -> validate command
  -> enqueue expansion job
  -> fake provider returns SearchBatch
  -> build topic/page patch
  -> apply graph mutation atomically
  -> recompute drift
  -> journal revision
  -> publish ordered SSE event
  -> export and import project snapshot
```

This stage proves the application architecture before live integration.

## Source Layout

Add files as the checkpoints need them:

```text
src/domain/ports/
  search_provider.hpp
  page_extractor.hpp
  project_repository.hpp
  event_publisher.hpp

src/application/
  project_service.hpp
  project_service.cpp
  graph_service.hpp
  graph_service.cpp
  job_service.hpp
  job_service.cpp
  expansion_service.hpp
  expansion_service.cpp
  expansion_job_runner.hpp
  expansion_job_runner.cpp
  event_patch_builder.hpp
  event_patch_builder.cpp

src/api/
  project_routes.hpp
  project_routes.cpp
  expansion_routes.hpp
  expansion_routes.cpp
  sse_hub.hpp
  sse_hub.cpp

src/infrastructure/json/
  json_project_writer.hpp
  json_project_writer.cpp
  json_project_importer.hpp
  json_project_importer.cpp

tests/application/
tests/api/
tests/infrastructure/json/
```

Tests may provide an in-memory `ProjectRepository` and a fake
`EventPublisher`. Production jobs can begin with an in-process worker before a
durable worker is needed.

## Checkpoint 3.1: Ports And Fake Search

### Code To Write

Define the application-facing search contract:

```cpp
struct SearchRequest {
    TopicId topicId;
    std::string queryText;
    SearchSettings settings;
};

struct SearchWarning {
    std::string code;
    std::string message;
    std::optional<std::string> engine;
};

struct SearchBatch {
    std::vector<SearchPageResult> pages;
    std::vector<SerpTopicFeature> topicFeatures;
    std::vector<SearchWarning> warnings;
    std::vector<std::string> failedEngines;
};

class SearchProvider {
  public:
    virtual ~SearchProvider() = default;
    virtual Result<SearchBatch, SearchError> search(
            const SearchRequest& request) = 0;
};
```

The fake should be a test implementation:

```cpp
class FakeSearchProvider final : public SearchProvider {
  public:
    explicit FakeSearchProvider(std::vector<FakeSearchResponse> responses);
    Result<SearchBatch, SearchError> search(
            const SearchRequest& request) override;

    const std::vector<SearchRequest>& requests() const;
};
```

Use C++ helper builders for domain-level `SearchBatch` data in this stage. Do
not introduce OpenSERP DTOs into tests yet. Stage 4 owns recorded upstream JSON
and the mapper that turns it into `SearchBatch`.

### Code Steps

1. Define the port in terms of domain types only.
2. Give the fake a queue of successes, partial warnings, failures, and delayed
   responses.
3. Record every request so tests can prove whether it was called.
4. Keep fixture construction in a named helper such as
   `makeBasicExpansionBatch()`, not repeated inline object graphs.
5. Keep OpenSERP headers and JSON field names out of the fake.

### Test Contract

- The fake returns the queued batch for the expected query.
- Repeated calls are observable through `requests()`.
- An empty response is valid and produces an empty patch.
- A failure result is represented explicitly, not as an empty success.

## Checkpoint 3.2: Project Creation

### Code To Write

Add a command and a project service method:

```cpp
struct CreateProjectCommand {
    std::string title;
    std::string originLabel;
    std::string originSearchText;
    ProjectSettings settings;
    bool expandOrigin = false;
};

class ProjectService {
  public:
    Result<ProjectSnapshot, ProjectError> createProject(
            const CreateProjectCommand& command);
};
```

The service should:

1. Validate non-empty title, origin label, and search text.
2. Generate project and topic IDs through an injected ID generator.
3. Read the timestamp from `Clock`.
4. Create the origin topic with provenance `origin`, depth `0`, and no parent.
5. Set both active topic and active path to the origin.
6. Set revision `1`.
7. Return a public snapshot without exposing an internal mutable project.

The HTTP route should parse and validate JSON, call `ProjectService`, and map
success to `201`. It must not construct graph nodes itself.

### Test Contract

- Valid request returns `201`.
- Origin exists with depth `0`.
- Active topic equals the origin.
- Page collections are empty.
- Revision starts at `1`.
- No provider call occurs when `expandOrigin` is false.
- Invalid or empty input returns `400` validation error.
- A generated project can be validated by Stage 2 rules.

## Checkpoint 3.3: Expansion Job

### Code To Write

Create explicit job state and queue behavior:

```cpp
enum class JobStatus {
    queued,
    running,
    completed,
    failed,
    cancelled,
    interrupted,
};

struct JobRecord {
    JobId id;
    ProjectId projectId;
    JobKind kind;
    JobStatus status;
    std::optional<PublicError> error;
    std::chrono::system_clock::time_point createdAt;
};

class JobService {
  public:
    Result<QueuedJob, ProjectError> enqueue(ExpansionCommand command);
    Result<JobRecord, ProjectError> get(JobId id) const;
    Result<void, ProjectError> cancel(JobId id);
};
```

Searches run on a worker pool. Graph mutation for a project runs only on that
project's serial mutation strand
([ADR 0010](../adr/0010-project-mutation-strand.md)). At most 2 expansion jobs
per project are `running`; the rest stay `queued` in submission order. Do not
call the provider on the HTTP request thread. Expansion is additive and does
not take `expectedProjectRevision`.

### Code Steps

1. Validate the expansion request without calling the provider.
2. Deduplicate a request with the same topic, search text, and effective
   settings against the active or latest completed job unless `forceRefresh`
   is set.
3. Create a `queued` job and return its ID.
4. Move the job to `running` only on the worker thread.
5. Pass cancellation into the provider through a token or request context.
6. Record one terminal state exactly once.
7. Preserve the upstream failure details behind the stable public error code.

State transitions:

```text
queued -> running -> completed
                  -> failed
                  -> cancelled
                  -> interrupted
```

### Test Contract

- Expansion POST returns `202` with a job ID.
- The provider has not been called when the request returns.
- Duplicate active requests return the same job.
- Cancel before execution prevents the provider call.
- A provider error produces `failed`, not `completed`.
- Terminal state cannot be overwritten by a later event.
- Concurrent reads do not observe a partially initialized job.

## Checkpoint 3.4: Expansion Pipeline And Graph Patch

### Code To Write

Create a declarative patch that can be validated and applied atomically:

```cpp
struct ExpansionPatch {
    TopicId sourceTopicId;
    std::vector<TopicCandidate> suggestedTopics;
    std::vector<PageCandidate> pages;
    std::vector<OccurrenceCandidate> occurrences;
    std::vector<TopicRelationCandidate> relations;
    ExpansionSummary summary;
    std::vector<SearchWarning> warnings;
};
```

`ExpansionService::execute()` should read like this:

```text
load project revision
call SearchProvider
extract structured and title candidates
merge and deduplicate topics
resolve page identities
build ExpansionPatch
ask GraphService to apply the patch
recompute drift
append the delta to the recovery journal
build the public event patch
return completion metadata
```

Keep each step in its own function. The orchestration body should remain around
20 to 35 lines and must not parse JSON, normalize URLs, perform scoring
arithmetic, write files, or serialize SSE.

Suggested responsibilities:

- `CandidateExtractor`: feature/title conversion.
- `CandidateMerger`: deduplication and limit.
- `PageKeyResolver`: page identity.
- `GraphService`: graph mutation only.
- `DriftService`: drift calculation.
- `ProjectService`: complete mutation, revision, and persistence boundary.
- `EventPatchBuilder`: public event payload.

### Atomicity

Build and validate the entire patch before mutating the current project. One
approach is to apply the patch to a copy, validate the copy, then replace the
stored project and increment its revision.

### Test Contract

- Two identical URLs create one page and two occurrences.
- Organic results create page nodes.
- AI summaries and ads do not create page nodes.
- People-also-ask rows create topic suggestions.
- Structured suggestions retain provenance.
- Duplicate suggestions do not create duplicate topics.
- A partial engine result retains usable pages and warnings.
- An all-engine failure leaves project revision and graph unchanged.
- A patch referencing a missing topic or page is rejected before mutation.
- Drift is recomputed after the patch rather than accepted from the provider.

## Checkpoint 3.5: SSE Events

### Code To Write

Add:

```cpp
struct ProjectEvent {
    std::string eventName;
    std::string eventId;
    ProjectId projectId;
    std::optional<JobId> jobId;
    std::uint64_t projectRevision;
    nlohmann::json data;
};

class EventPublisher {
  public:
    virtual ~EventPublisher() = default;
    virtual void publish(ProjectEvent event) = 0;
};

class SseHub final : public EventPublisher {
  public:
    void publish(ProjectEvent event) override;
};
```

SSE transport code belongs in `api`. Job state changes should call
`EventPublisher`; they should not know how a socket encodes an event.

### Code Steps

1. Register an authenticated `GET /api/events` connection.
2. Assign each connection an outgoing queue.
3. Encode `event:`, `id:`, and `data:` fields.
4. Publish events in mutation-strand order. Non-mutating events carry the
   current `projectRevision` unchanged.
5. On completion, append the delta to the recovery journal before publishing
   the completed event.
6. Drop a disconnected client without blocking job execution.
7. On reconnect, reload a project snapshot because v1 has no durable event
   replay.

### Test Contract

- Every event includes project and job identifiers where applicable.
- Event order is `expansion.queued`, `expansion.started`,
  `expansion.completed`.
- Revision numbers never decrease; only mutating events increase them.
- Event data is valid JSON.
- A disconnected client does not block completion.
- A reconnect plus snapshot reload restores committed graph state.
- Failure publishes `expansion.failed` and no completed event.

## Checkpoint 3.6: Export, Import, And Reopen

### Code To Write

Implement JSON mapping in infrastructure:

```cpp
class JsonProjectWriter {
  public:
    Result<std::string, ProjectError> serialize(const Project& project) const;
};

class JsonProjectImporter {
  public:
    Result<Project, ProjectError> parse(std::string_view json) const;
};

class SchemaMigrator {
  public:
    Result<Project, ProjectError> migrate(Project project) const;
};
```

The importer sequence is:

```text
parse strict JSON
-> reject unsupported future version
-> migrate older version sequentially
-> map fields to domain types
-> validate graph and navigation invariants
-> recalculate derived score
```

Do not serialize domain maps directly without an explicit mapping function.
The JSON contract uses named arrays and stable versioned field names.

### Test Contract

1. Create a project and complete one expansion.
2. Serialize it to JSON.
3. Parse it into a new project session.
4. Compare IDs, graph references, occurrences, provenance, and origin.
5. Confirm active navigation is restored.
6. Confirm drift is recalculated rather than trusted.
7. Confirm malformed references and duplicate IDs are rejected.
8. Confirm a future schema version returns `schema_unsupported`.

## Manual Fake Workflow

After the test UI exists, perform:

1. Create project `Event systems`.
2. Set origin topic to `event sourcing`.
3. Confirm no search starts automatically.
4. Click `Explore topic`.
5. Confirm a pending topic appears.
6. Confirm the completed patch contains result and suggestion counts.
7. Select a suggestion.
8. Click `Set as root`.
9. Confirm the original origin remains visible in the breadcrumb.
10. Export the project.

## Stage 3 Review

Inspect these responsibilities in the diff:

- `ExpansionService` coordinates but does not own mapping or mutation.
- `GraphService` is the only component that mutates graph entities.
- `ProjectService` owns revision and atomic project replacement.
- `JobService` owns job state transitions.
- `EventPatchBuilder` creates the public event payload.
- `SseHub` transports events.
- JSON mapping stays in infrastructure.

## Gate

- The full workflow uses the fake provider only.
- No live OpenSERP request is made.
- SSE event order and failure behavior are tested.
- All-engine failure is atomic.
- Save and reopen preserve the graph contract.
- You can trace each patch stage to an owning class.
