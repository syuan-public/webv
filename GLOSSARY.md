# Glossary

Domain terms for webv. Use these names in code, tests, issues, and documents.
Build and tooling terms live in [docs/manual/appendices.md](docs/manual/appendices.md#glossary).

## Graph

- **Project**: One exploration graph with its settings; saved as one portable
  JSON document.
- **Origin topic**: The first topic of a project. Immutable, never deleted, and
  the reference point for drift.
- **Topic**: A query or conceptual branch in the graph. Has a `label` (display
  text) and a `searchText` (what is sent to search). Renaming changes only the
  label.
- **Topic tree**: The tree formed by `parentTopicId`, rooted at the origin.
  _Avoid_: navigation tree.
- **Depth / hops**: A topic's distance from the origin in the topic tree. The
  `hops` input to drift. Re-rooting and topic edges never change it.
- **Topic edge**: A relation between topics (`origin_branch`, `suggested`,
  `manual`) that does not change the topic tree.
- **Active topic**: The topic currently in focus. Changed by re-rooting.
  _Avoid_: root, current root, active expansion.
- **Re-root**: Changing the active topic. Never changes the origin, the tree, or
  drift.
- **Page**: A search result destination, unique per project by identity key.
- **Identity key**: The per-project unique key of a page, for example
  `direct:https://example.com/a`.
- **Fallback identity**: An identity built for a Google redirect result that
  has no usable destination URL. Not extractable.
- **Occurrence**: Evidence that a page appeared for a topic, engine, language,
  and rank.
- **Provenance**: Why a topic, relation, or page exists.
- **Suggestion**: A topic candidate from engine features or title heuristics.
  Never expanded automatically.

## Search

- **Expansion**: A user-triggered search for one topic that adds suggestions,
  pages, and occurrences.
- **Engine tier**: One of `main`, `secondary`, `backup`; an ordered list of
  engines.
- **Cascade**: The order of an expansion's searches: main tier, then secondary
  if main failed or fell short, then backup engines one at a time.
- **Failed engine**: An engine that returned an error or timed out for one
  search; reported in `failedEngines`.
- **Extraction**: User-triggered conversion of a direct page to Markdown.

## Scoring

- **Drift**: `100 * (0.6 * hops / (hops + 3) + 0.4 * (1 - similarity))`.
- **Similarity**: A 0..1 score between the origin's search text and a topic's
  search text, produced by the `RelevanceScorer` port.
- **RelevanceScorer**: The port that produces similarity. `LexicalScorer` is
  its v1 implementation. _Avoid_: calling the port LexicalScorer.

## Runtime

- **Mutation strand**: The serial executor of one open project. All graph
  mutation, revision increments, journal appends, and event publishing for
  that project run on it in order.
- **Project revision**: A counter incremented once per applied mutation.
- **Job**: Long-running accepted work (expansion, extraction) executed off the
  request path.
- **Recovery journal**: Per-project deltas and periodic snapshots in local
  application data, used to restore unsaved work after a crash.
- **Save acknowledgement**: The browser's report that a user file was written
  at a given revision; lets the service compact the journal.
- **Startup secret**: A single-use secret, valid for 300 seconds, exchanged at
  `/api/session/launch` for a session cookie.
- **Public base URL**: The origin the browser uses to reach the service; it
  determines the allowed `Host`, the cookie name, and the printed launch URL.
