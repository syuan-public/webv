# Stage 5: Minimal Workbench

## Outcome

Build the first usable browser experience around the tested backend:

- Project creation.
- Project settings.
- Manual topic expansion.
- Pending and failed job states.
- Topic and page graph.
- Result list and inspector.
- Re-root.
- Drift explanation.
- On-demand extraction.

React presents server state and sends commands. It does not decide page
identity, graph mutation, candidate merging, or drift.

## Source Layout

Create Vite and React files in this order:

```text
web/
  package.json
  tsconfig.json
  vite.config.ts
  index.html
  src/
    main.tsx
    App.tsx
    api/
      contracts.ts
      api-client.ts
    state/
      workspace-reducer.ts
      graph-patch-reducer.ts
      project-session.ts
      workspace-context.tsx
    events/
      sse-client.ts
      sse-parser.ts
      event-dispatcher.ts
      expansion-event-handler.ts
      extraction-event-handler.ts
    controllers/
      workspace-controller.ts
      reroot-controller.ts
      extraction-controller.ts
    graph/
      graph-canvas.tsx
      graph-elements.ts
    features/
      project-tabs/
      project-create/
      search-settings/
      search-panel/
      result-list/
      topic-inspector/
    styles/
```

Do not create every directory before it has a component. Start with the workbench
shell, then add only the files needed by the active checkpoint.

## Checkpoint 5.1: Frontend Foundation

### Code To Write

Create the Vite React TypeScript project and configure a development proxy:

```ts
server: {
  host: '127.0.0.1',
  port: 5173,
  proxy: {
    // Forward without changeOrigin so Host stays 127.0.0.1:5173.
    '/api': 'http://127.0.0.1:7311',
  },
}
```

Start the backend with `--no-browser --port 7311
--public-base-url http://127.0.0.1:5173`. It prints a one-time launch URL on
the Vite origin; opening it signs the dev browser in through the proxy
([ADR 0008](../adr/0008-session-launch-and-local-hardening.md)).

The production build must use relative `/api` paths (including
`/api/events`) because the C++ service serves the built frontend.

Create typed API contracts in `web/src/api/contracts.ts`. Mirror only public
types from [api.md](../api.md). Do not copy C++ domain types or OpenSERP JSON.

```ts
export type ProjectId = string;
export type TopicId = string;
export type PageId = string;
export type JobId = string;

export interface ProjectSnapshot {
  projectId: ProjectId;
  revision: number;
  originTopicId: TopicId;
  activeTopicId: TopicId;
  title: string;
  topics: TopicNode[];
  pages: PageNode[];
  topicEdges: TopicEdge[];
  occurrences: PageOccurrence[];
  settings: ProjectSettings;
  navigation: NavigationState;
}
```

### Code Steps

1. Create the Vite configuration and package scripts.
2. Add React and TypeScript source entry points.
3. Create a typed `ApiClient` that wraps `fetch`.
4. Centralize status-code and error-envelope handling in `ApiClient`.
5. Keep `main.tsx` limited to mounting the app and installing providers.
6. Do not add a state library unless its dependency is explicitly reviewed and
   approved. Use reducers or a small local store for the first version.

### Commands

```powershell
Set-Location 'D:\Dev_Spaces\webv\web'
npm install
npm run dev -- --host 127.0.0.1 --port 5173
```

Expected:

```text
Local: http://127.0.0.1:5173/
```

Build check:

```powershell
npm run build
```

### Gate

- The app mounts.
- Vite proxies API requests during development.
- The build produces `web/dist`.
- No OpenSERP DTO type appears in frontend code.

## Checkpoint 5.2: Workspace Shell And Project Creation

### Code To Write

Create the unframed working screen:

- Project tab strip across the top.
- Search/settings controls in a compact left region.
- Graph canvas in the main region.
- Result list for the selected topic.
- Inspector for the selected result.
- Drift indicator tied to the active topic.

Use semantic form controls:

- Text input for project title.
- Text input for origin topic.
- Checkbox only if `Expand origin` is offered.
- Button for `Create project`.

Create a controller:

```ts
class WorkspaceController {
  async createProject(command: CreateProjectCommand): Promise<void>;
  async requestExpansion(command: ExpansionCommand): Promise<void>;
}
```

The controller sequence is:

```text
validate local form shape
-> call ApiClient
-> add pending state when appropriate
-> apply returned snapshot or job envelope
-> surface public error
```

### Test Contract

- Empty title or origin topic is blocked before submit.
- Valid create request calls the typed API once.
- Success adds a project tab and selects it.
- The origin is the only topic node.
- Active root equals origin.
- Result list is empty.
- Drift shows `0`.
- No expansion call occurs when `expandOrigin` is false.
- API validation errors render in a stable notice area.

## Checkpoint 5.3: Project Search Settings

### Code To Write

Create a form model with explicit types:

```ts
type EngineName = 'google' | 'bing' | 'duckduckgo' | 'yandex' | 'baidu' | 'ecosia';

interface SearchSettingsDraft {
  engineTiers: { main: EngineName[]; secondary: EngineName[]; backup: EngineName[] };
  mode: 'balanced' | 'fast' | 'any';
  languages: string[];          // 1 to 3 codes
  maxExtractionBytes: number;
  region: string | null;
  resultLimit: number;
  suggestionLimit: number;
}
```

Use:

- An ordered list per engine tier (main, secondary, backup) with move controls.
- A segmented control for mode.
- A multi-value language input capped at 3 entries.
- Empty input mapped to `null` for region.
- Numeric inputs or steppers for limits.

Keep draft validation in a pure function:

```ts
validateSearchSettings(draft): ValidationResult
```

### Test Contract

- Invalid limits are rejected before submit.
- Empty region becomes `null`.
- Zero or more than 3 languages is rejected before submit.
- An engine in two tiers, or an empty main tier, is rejected before submit.
- Engine order within each tier is preserved.
- Changing settings updates the current project settings, not global defaults.
- Settings round-trip through project save and reopen.

## Checkpoint 5.4: Expansion And Pending State

### Code To Write

Create reducers for command and event transitions:

```ts
function addPendingExpansion(
  state: WorkspaceState,
  command: ExpansionCommand,
): WorkspaceState;

function applyExpansionStarted(
  state: WorkspaceState,
  event: ExpansionStartedEvent,
): WorkspaceState;

function applyExpansionCompleted(
  state: WorkspaceState,
  event: ExpansionCompletedEvent,
): WorkspaceState;
```

The frontend should display pending state immediately, but it must not invent
graph results. Only a server event patch can add server-authoritative pages,
topics, or edges.

### Code Steps

1. Add a pending marker for the requested topic.
2. Call the expansion endpoint.
3. Store the returned job ID.
4. Move the marker to running when the started event arrives.
5. Apply the completed event patch.
6. Clear the pending marker.
7. Show partial warnings without blocking graph interaction.
8. Show failed state on the topic or in the inspector.
9. Keep the project marked dirty only after a committed server patch.

### Test Contract

- Pending appears before the expansion request resolves.
- A queued response stores the job ID.
- Started does not show completion.
- Completed applies the patch exactly once.
- Duplicate event IDs are ignored.
- Failed state does not add partial graph nodes.
- A warning is displayed without a blocking modal.
- Suggestions do not expand automatically.

## Checkpoint 5.5: Graph And Results

### Code To Write

Keep graph conversion separate from Cytoscape mounting:

```ts
function toGraphElements(snapshot: ProjectSnapshot): cytoscape.ElementDefinition[];
function applyGraphPatch(
  current: ProjectSnapshot,
  patch: ServerGraphPatch,
): ProjectSnapshot;
```

`GraphCanvas` owns:

- Cytoscape instance lifecycle.
- Selection callbacks.
- Pan and zoom state.
- Applying new elements and removed references.

`ResultList` owns:

- Rows for the selected topic.
- Title, domain, engine, rank, and identity warning.
- Selection callback.

`TopicInspector` owns:

- Topic provenance.
- Search text and label.
- Related occurrence summary.

`PageInspector` owns:

- Snippet.
- Source and engine rank.
- Extraction state and content when complete.

### Interaction Contract

- Clicking a topic selects it.
- Clicking a page selects it.
- Double-clicking a topic requests a re-root.
- A context action also exposes `Set as root`.
- Selecting a suggestion shows its provenance.
- Redirect fallback pages show why extraction is disabled.

### Visual Contract

- Topics and pages have different shapes and labels.
- Rank is secondary to the title.
- Loading and failed markers are attached to a stable node position.
- The graph region does not cause horizontal page scrolling as density grows.
- The empty state explains the next action without becoming a marketing page.

### Test Contract

- Graph element conversion preserves node IDs and edge endpoints.
- Topic and page selection update the inspector.
- A re-root request includes the selected topic ID and expected revision.
- Redirect pages expose a blocked extraction state.
- Repeated graph patch application does not duplicate elements.

## Checkpoint 5.6: Re-root And Drift

### Code To Write

The re-root controller sends:

```ts
interface RerootCommand {
  topicId: TopicId;
  expectedProjectRevision: number;
}
```

On success, replace the server snapshot or apply the returned patch. Do not
change `originTopicId`.

The drift display needs:

- Total score.
- Hop count.
- Hop contribution.
- Similarity contribution.
- A short explanation of why re-rooting does not reset drift.

### Test Contract

1. Complete an origin expansion.
2. Select a suggested topic.
3. Request re-root.
4. Apply the server response.
5. Assert breadcrumb and active topic changed.
6. Assert the original remains in the graph.
7. Assert drift still uses origin hops.
8. Select the original topic again.
9. Assert drift recalculates without deleting the exploration tree.

Also test a stale revision response: the UI must surface `409 conflict` and
reload the project snapshot instead of silently overwriting the server state.

## Checkpoint 5.7: Page Extraction

### Code To Write

Create a typed extraction command and event handlers:

```ts
interface ExtractionCommand {
  projectId: ProjectId;
  pageId: PageId;
}
```

The UI should support:

- `none` to `loading`.
- `loading` to `complete`.
- `loading` to `failed`.
- `blocked` for redirect fallback.
- `too_large` for oversized content.

Do not display extracted content until the server reports `complete`. Load it
on demand from `GET /api/projects/{projectId}/pages/{pageId}/content`;
snapshots do not include it.

### Test Contract

- A direct result offers extraction.
- A redirect fallback disables extraction with an explanation.
- Loading state appears after a queued job.
- Completed content appears only after the completed event.
- Failed extraction keeps the page and source metadata.
- Extracted content survives project save and reopen.

## Checkpoint 5.8: Frontend Verification

Add Vitest tests for:

- API error mapping.
- Project creation form validation.
- Search settings validation.
- Graph patch reducer.
- Duplicate SSE event handling.
- Pending, running, completed, and failed expansion state.
- Re-root command and stale revision handling.
- Drift explanation rendering.
- Extraction state transitions.

Add Playwright acceptance tests after the backend test harness can start the
service and fake provider deterministically.

### Commands

```powershell
npm run lint
npm run test
npm run build
```

## Stage 5 Review

Inspect for:

- Graph mutation logic implemented in React.
- API DTOs used directly as Cytoscape elements.
- `fetch` calls inside presentational components.
- SSE parsing mixed with graph reducers.
- Duplicate application of the same event ID.
- Missing loading, failed, or conflict states.
- Absolute API base URLs in production code.

## Gate

- Lint, unit tests, and production build pass.
- The complete manual rabbit-hole flow works against the fake backend.
- Pending, completed, and failed expansion states are visible.
- Re-root preserves origin and updates drift.
- No frontend code decides graph truth.
