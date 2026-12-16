# Code Flow

This document describes function-level responsibilities. Each diagram node
represents a class responsibility or a small function rather than a complete
feature hidden inside one method.

## Expansion Flow

```mermaid
flowchart LR
  subgraph HTTP["HTTP Boundary"]
    A1["ApiRouter.expandTopic()"]
    A2["RequestValidator.validateExpansion()"]
    A3["DtoMapper.toExpansionCommand()"]
  end

  subgraph JOBS["Job Orchestration"]
    B1["ExpansionService.createCommand()"]
    B2["JobService.enqueue()"]
    B3["ExpansionJobRunner.run()"]
    B4["ExpansionService.execute()"]
  end

  subgraph SEARCH["OpenSERP Adapter"]
    C1["SearchProvider.search()"]
    C2["OpenSerpClient.buildRequest()"]
    C3["HttpTransport.send()"]
    C4["JsonParser.parseSearch()"]
    C5["ResponseMapper.mapEnvelope()"]
    C6["ResponseMapper.mapOrganicResults()"]
    C7["ResponseMapper.mapSerpFeatures()"]
  end

  subgraph TOPICS["Topic Pipeline"]
    D1["CandidateExtractor.fromFeatures()"]
    D2["CandidateExtractor.fromTitles()"]
    D3["CandidateMerger.merge()"]
    D4["TopicNormalizer.normalizeLabel()"]
    D5["TopicNormalizer.deduplicate()"]
  end

  subgraph PAGES["Page Identity"]
    E1["PageKeyResolver.resolve()"]
    E2{"Google redirect?"}
    E3["GoogleRedirectIdentity.makeKey()"]
    E4["UrlCanonicalizer.normalize()"]
    E5["TrackingParameterFilter.remove()"]
  end

  subgraph GRAPH["Graph Mutation"]
    F1["GraphService.upsertTopic()"]
    F2["GraphService.upsertPage()"]
    F3["GraphService.upsertOccurrence()"]
    F4["GraphService.addTopicRelations()"]
    F5["GraphService.recordExpansion()"]
  end

  subgraph SCORE["Drift Scoring"]
    G1["DriftService.compute()"]
    G2["TextNormalizer.normalize()"]
    G3["RelevanceScorer.score() (LexicalScorer)"]
    G4["DriftService.combine()"]
  end

  subgraph STORE["Persistence And Events"]
    H1["ProjectService.applyPatch()"]
    H2["RecoveryJournal.append()"]
    H3["EventPatchBuilder.build()"]
    H4["SseHub.publishCompleted()"]
  end

  subgraph FAIL["Failure Path"]
    X1["JobService.markFailed()"]
    X2["ErrorMapper.toPublic()"]
    X3["RecoveryJournal.appendFailure()"]
    X4["SseHub.publishFailed()"]
  end

  A1 --> A2 --> A3 --> B1 --> B2 --> B3 --> B4 --> C1
  C1 --> C2 --> C3 --> C4 --> C5
  C5 --> C6 --> E1
  C5 --> C7 --> D1
  C6 --> D2

  E1 --> E2
  E2 -- yes --> E3 --> F2
  E2 -- no --> E4 --> E5 --> F2

  D1 --> D3
  D2 --> D3
  D3 --> D4 --> D5 --> F1
  F1 --> F4
  F2 --> F3
  F4 --> F5
  F5 --> G1
  G1 --> G2 --> G3 --> G4
  G4 --> H1 --> H2 --> H3 --> H4

  B3 -. "any stage returns an error" .-> X1
  X1 --> X2 --> X3 --> X4
```

`ExpansionService.execute()` sequences the stages. It must not parse upstream
JSON, resolve URLs, score text, write recovery data, or publish SSE directly.

`SearchProvider.search()` runs the engine-tier cascade once per configured
language ([ADR 0011](adr/0011-engine-tiers-and-languages.md)). Searches run on
the worker pool. Stages `F1` through `H4` run on the project's mutation strand
in the order shown ([ADR 0010](adr/0010-project-mutation-strand.md)). Every
stage returns a `Result`; no stage throws
([ADR 0012](adr/0012-error-values.md)).

## Frontend Interaction Flow

```mermaid
flowchart TB
  subgraph INPUT["User Interaction"]
    U1["SearchPanel.submit()"]
    U2["GraphCanvas.onTopicClick()"]
    U3["InspectorPanel.onExtractClick()"]
    U4["ProjectTabs.onOpen()"]
    U5["ProjectTabs.onSave()"]
  end

  subgraph CONTROL["Controllers"]
    V1["WorkspaceController.requestExpansion()"]
    V2["RerootController.request()"]
    V3["ExtractionController.request()"]
    V4["ProjectFileController.open()"]
    V5["ProjectFileController.save()"]
  end

  subgraph API["Typed API Boundary"]
    W1["ApiClient.postExpansion()"]
    W2["ApiClient.postReroot()"]
    W3["ApiClient.postExtraction()"]
    W4["ApiClient.importProject()"]
    W5["FileAccessAdapter.openJson()"]
    W6["FileAccessAdapter.saveJson()"]
  end

  subgraph EVENTS["SSE Processing"]
    S1["SseClient.connect()"]
    S2["SseParser.parseEvent()"]
    S3["EventDispatcher.route()"]
    S4["ExpansionEventHandler.handle()"]
    S5["ExtractionEventHandler.handle()"]
    S6["ProjectEventHandler.handle()"]
  end

  subgraph STATE["Frontend State"]
    T1["WorkspaceStore.addPendingTopic()"]
    T2["GraphPatchApplier.apply()"]
    T3["GraphStore.replaceSlice()"]
    T4["ProjectSession.markDirty()"]
    T5["ProjectSession.applySnapshot()"]
    T6["NoticeCenter.showError()"]
  end

  subgraph VIEW["Presentation"]
    R1["GraphCanvas.renderPatch()"]
    R2["ResultList.refresh()"]
    R3["InspectorPanel.render()"]
    R4["DriftMeter.update()"]
    R5["Breadcrumb.update()"]
  end

  U1 --> V1 --> T1 --> W1
  U2 --> V2 --> W2
  U3 --> V3 --> W3
  U4 --> V4 --> W5 --> W4 --> T5
  U5 --> V5 --> W6

  S1 --> S2 --> S3
  S3 --> S4 --> T2
  S3 --> S5 --> T2
  S3 --> S6 --> T5
  S3 -. failure .-> T6

  T2 --> T3 --> T4
  T3 --> R1
  T3 --> R2
  T3 --> R3
  R1 --> R4
  R1 --> R5
  T5 --> R1
```

React components do not fetch and mutate graph state at the same time.
Controllers issue commands, event handlers map server events, and presentation
components render the resulting state.

## Persistence Flow

```mermaid
flowchart LR
  P1["ProjectFileController.open()"] --> P2["FileAccessAdapter.openJson()"]
  P2 --> P3["ApiClient.importProject()"]
  P3 --> P4["ProjectImporter.parse()"]
  P4 --> P5["SchemaMigrator.migrate()"]
  P5 --> P6["ProjectValidator.validate()"]
  P6 --> P7["ProjectService.openTab()"]

  Q1["ProjectFileController.save()"] --> Q2["ProjectService.exportSnapshot()"]
  Q2 --> Q3["ProjectValidator.validate()"]
  Q3 --> Q4["JsonProjectWriter.serialize()"]
  Q4 --> Q5["FileAccessAdapter.saveJson()"]
  Q5 --> Q6["ApiClient.acknowledgeSave()"]
  Q6 --> Q7["ProjectService.markSaved()"]
  Q7 --> Q8["RecoveryJournal.compact()"]
```

## Core Ports

```text
SearchProvider.search(SearchRequest) -> SearchBatch
PageExtractor.extract(ExtractionRequest) -> ExtractedPage
RelevanceScorer.score(OriginText, TopicText) -> SimilarityScore
RecoveryStore.append(ProjectId, ProjectDelta) -> Result<void>
RecoveryStore.writeSnapshot(ProjectId, ProjectSnapshot) -> Result<void>
EventPublisher.publish(ProjectEvent) -> void
```

Every fallible port returns a `Result`. There is no project repository port:
the open project lives in memory and user files are written by the browser
([ADR 0009](adr/0009-live-project-state-and-recovery.md)).

Infrastructure implements these ports. Application code must not depend on
concrete HTTP, filesystem, or OpenSERP classes.

## Function Design Rules

- `ExpansionService.execute()` only coordinates the stages shown above.
- Pure helpers normalize text, merge suggestions, resolve identities, and
  calculate scores without I/O.
- Only `GraphService` mutates topics, pages, occurrences, edges, and focus.
- Only `ProjectService` accepts a complete project mutation.
- Only `RecoveryJournal` writes recovery data.
- Only `SseHub` publishes SSE events.
- Frontend container components pass callbacks; presentational components do
  not call APIs directly.
- Split a method further when it contains multiple external effects, multiple
  independent decisions, or a parsing and domain-mutation phase in one body.
