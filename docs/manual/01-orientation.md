# Chapter 1: Orientation

## Big Idea

`webv` turns a sequence of searches into an inspectable graph. You choose a
topic, view its search results, choose a related topic, and continue exploring
without losing where you started.

```text
Your browser
    |
    | REST commands and SSE events
    v
C++ webv service
    |
    | search and page extraction
    v
OpenSERP container on 127.0.0.1:7000
```

The C++ service is the authority. It decides how a search response becomes a
topic, page, occurrence, edge, drift score, or project mutation. The browser
only presents that state and sends commands.

## What You Are Building

The first usable version supports:

- Creating a project with an origin topic.
- Searching through configured OpenSERP engines.
- Adding organic results to a graph.
- Turning structured related questions into topic suggestions.
- Adding manual topics.
- Clicking a related topic to re-root the view.
- Calculating distance from the original topic.
- Opening a result and extracting its Markdown.
- Saving the project as portable JSON.
- Reopening and recovering projects.

The first version does not support recursive crawling, automatic breadth
exploration, LLM-authored reports, or an MCP server.

The C++ implementation is split into a small `webv` executable and one internal
shared library named `webv_core`. The executable owns startup and composition;
the core library contains the API, application, and infrastructure code. This is
a deployment boundary, not a plugin system and not a public ABI promise.

## The Five Main Components

### 1. Domain

The domain contains plain project concepts:

- A project owns topics, pages, topic edges, and page occurrences.
- A topic records search text, provenance, parent, and depth.
- A page records stable identity and optional extracted content.
- A page occurrence records which topic and engine produced a result.

Domain code does not know HTTP, OpenSERP JSON, files, or React.

### 2. Application

Application services coordinate a use case:

- `ExpansionService` takes a search command and runs the pipeline.
- `GraphService` applies graph changes according to domain rules.
- `DriftService` calculates how far a topic is from the origin.
- `ProjectService` serializes mutations.
- `JobService` tracks queued, running, completed, and failed work.

This layer decides order and failure behavior. It calls interfaces ("ports")
rather than concrete OpenSERP or filesystem classes.

### 3. Infrastructure

Infrastructure talks to the outside world:

- `OpenSerpClient` sends HTTP requests.
- `ResponseMapper` converts OpenSERP JSON to domain search results.
- `UrlCanonicalizer` creates stable page identity.
- `JsonProjectStore` reads and writes project files.
- `RecoveryJournal` stores local crash-recovery data.

Infrastructure implements interfaces declared by the domain or application.

### 4. API

The API layer:

- Parses HTTP requests.
- Validates input.
- Authenticates the local browser session.
- Converts commands to application calls.
- Converts results and errors to public JSON.
- Publishes SSE events.

It does not contain graph rules.

### 5. Web UI

React and Cytoscape.js:

- Display project state.
- Collect search settings and user actions.
- Send commands.
- Apply server event patches.
- Render topics, pages, result lists, breadcrumbs, and drift.

The UI does not decide whether two results are the same page or how drift is
calculated.

## Trace One Request

When you expand a topic:

1. `SearchPanel` sends a POST request.
2. `ApiRouter` validates the expansion command.
3. `ExpansionService` creates a job.
4. The job calls `SearchProvider`.
5. `OpenSerpClient` requests `/mega/search`.
6. `ResponseMapper` maps organic results and SERP features.
7. `PageKeyResolver` canonicalizes result identity.
8. `CandidateExtractor` creates topic suggestions.
9. `GraphService` upserts topics, pages, occurrences, and edges.
10. `DriftService` scores the active topic.
11. `ProjectService` journals the project mutation.
12. `SseHub` sends `expansion.completed`.
13. The browser applies the event and redraws.

This trace is expanded into function-level diagrams in
[code-flow.md](../code-flow.md).

## Project, Topic, Page, And Occurrence

These words must stay distinct:

- A **project** is one portable exploration file.
- A **topic** is a query or conceptual branch.
- A **page** is a unique web result within the project.
- An **occurrence** proves that a page appeared for a topic, engine, and rank.

If Bing and DuckDuckGo return the same URL, there is one page and two
occurrences.

## Origin And Active Root

- The **origin topic** is the first topic. It never changes.
- The **active root** is the topic currently used to center the view.
- Re-rooting changes the active root but preserves the origin and graph.
- Drift uses distance from the origin, not distance from the latest root.

## Learning Ownership

You own the implementation decisions:

- Which module owns each behavior.
- Which types cross which boundary.
- Project schema and graph invariants.
- Public API behavior.
- Drift formula and error policy.
- Every merge decision.
- The tests that prove each rule.

An AI assistant is optional. Use it for a second opinion, a code walkthrough, or
a diff review. Do not use it as a substitute for deciding what code belongs in
each layer.

You may not silently change dependencies, public routes, project fields,
scoring rules, page identity, or security boundaries. Those changes require an
explicit decision and a documentation update.

## How The Manual Teaches Code

Each checkpoint identifies:

1. The behavior that must exist.
2. The files that own that behavior.
3. The types and function signatures to create.
4. The order in which to implement them.
5. The tests and manual checks that prove the behavior.

You do not need to copy a complete reference implementation. You do need to
understand what kind of code belongs in each file before writing it.

## Knowledge Check

Before continuing, answer these in your journal:

1. Why does the browser not calculate drift?
2. Why can one page have several occurrences?
3. What changes when you re-root, and what does not change?
4. Which layer may parse OpenSERP JSON?
5. Which component is allowed to mutate graph nodes?

If any answer is unclear, reread the relevant section before starting Stage 1.
