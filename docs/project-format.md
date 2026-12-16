# Portable Project Format

## Purpose

One JSON document represents one portable project. It contains enough state to
reopen the graph, continue exploration, inspect extracted content, and restore
the active navigation path without relying on local application data.

The format is versioned independently of the HTTP API.

## Top-Level Structure

```json
{
  "schemaVersion": 1,
  "projectId": "uuid",
  "title": "Event-driven systems",
  "createdAt": "2026-12-04T09:00:00Z",
  "updatedAt": "2026-12-04T09:30:00Z",
  "originTopicId": "uuid",
  "activeTopicId": "uuid",
  "settings": {},
  "topics": [],
  "pages": [],
  "topicEdges": [],
  "pageOccurrences": [],
  "navigation": [],
  "layout": {}
}
```

## Settings

Project settings preserve the search configuration used for reproducibility.

```json
{
  "engineTiers": {
    "main": ["google"],
    "secondary": ["bing", "duckduckgo"],
    "backup": ["baidu", "yandex", "ecosia"]
  },
  "mode": "balanced",
  "languages": ["EN"],
  "region": null,
  "resultLimit": 10,
  "suggestionLimit": 5,
  "graphDensity": "balanced",
  "maxExtractionBytes": 2097152
}
```

- `engineTiers`: ordered engine lists searched as a cascade
  ([ADR 0011](adr/0011-engine-tiers-and-languages.md)). Accepted engines are
  `google`, `bing`, `duckduckgo`, `yandex`, `baidu`, and `ecosia`. An engine
  appears in at most one tier, and `main` is not empty.
- `mode`: `balanced`, `fast`, or `any`.
- `languages`: 1 to 3 OpenSERP language codes, each searched separately.
- `region`: OpenSERP region value or `null`.
- `resultLimit`: 1-100, default 10.
- `suggestionLimit`: 1-20, default 5.
- `graphDensity`: `compact`, `balanced`, or `extended`.
- `maxExtractionBytes`: positive integer, default 2097152 (2 MiB).

Global defaults live outside the project. A new project copies the global
defaults into its settings; project settings then apply until changed. After
a fresh install the global `languages` default is `["EN"]`.

## Topic Node

```json
{
  "id": "uuid",
  "label": "Event sourcing",
  "searchText": "event sourcing",
  "parentTopicId": null,
  "depth": 0,
  "provenance": {
    "kind": "origin",
    "sourceTopicId": null,
    "sourcePageId": null,
    "sourceFeatureId": null,
    "note": null
  },
  "createdAt": "2026-12-04T09:00:00Z"
}
```

Provenance kinds are `origin`, `engine_feature`, `title_heuristic`, `manual`,
and `imported`.

Renaming changes `label`. It does not silently rewrite `searchText`.

`depth` is the distance from the origin along `parentTopicId` and is the `hops`
input to drift ([ADR 0013](adr/0013-drift-hops-are-tree-depth.md)). It is
derived and recalculated on import.

## Page Node

```json
{
  "id": "uuid",
  "identityKey": "direct:https://example.com/path",
  "canonicalUrl": "https://example.com/path",
  "title": "Example page",
  "domain": "example.com",
  "snippet": "Search result summary",
  "identityStatus": "direct",
  "extraction": {
    "state": "complete",
    "format": "markdown",
    "content": "# Example page",
    "contentBytes": 15,
    "fetchedAt": "2026-12-04T09:20:00Z",
    "error": null
  }
}
```

Identity status is `direct`, `google_redirect_fallback`, or `imported_unknown`.
A fallback identity is stable within search contexts but is not treated as an
extractable destination. Only `direct` pages can be extracted.

`extraction.content` is present in portable files and in export. Live API
snapshots omit it; the UI reads it through the page content route.

Extraction states are `none`, `loading`, `complete`, `failed`, `blocked`, and
`too_large`.

## Page Occurrence

```json
{
  "id": "uuid",
  "topicId": "uuid",
  "pageId": "uuid",
  "engine": "bing",
  "rank": 3,
  "language": "EN",
  "resultType": "organic",
  "queryText": "event sourcing",
  "observedAt": "2026-12-04T09:10:00Z"
}
```

Occurrences preserve source rank and engine. They do not create duplicate page
nodes when the identity key is already present.

## Topic Edge

```json
{
  "id": "uuid",
  "sourceTopicId": "uuid",
  "targetTopicId": "uuid",
  "kind": "suggested",
  "provenanceKind": "engine_feature",
  "createdAt": "2026-12-04T09:10:00Z"
}
```

Edge kinds are `origin_branch`, `suggested`, and `manual`.

## Navigation

Navigation stores the active path and re-root history needed to restore the
view and explain drift:

```json
{
  "activeTopicId": "uuid",
  "pathTopicIds": ["origin-uuid", "topic-uuid"],
  "events": [
    {
      "kind": "reroot",
      "fromTopicId": "origin-uuid",
      "toTopicId": "topic-uuid",
      "at": "2026-12-04T09:15:00Z"
    }
  ]
}
```

The origin is never removed by re-rooting.

## Graph Layout

`layout` may contain saved node positions and viewport information:

```json
{
  "algorithm": "preset",
  "positions": {
    "topic-uuid": {"x": 100, "y": 50}
  },
  "viewport": {"zoom": 1.0, "panX": 0, "panY": 0}
}
```

Layout is optional and is never the source of graph truth.

## Invariants

- `projectId`, topic IDs, page IDs, edge IDs, and occurrence IDs are unique.
- Exactly one topic is the origin.
- The origin topic has no parent.
- Every other topic has a parent, and `parentTopicId` links form a tree rooted
  at the origin (no cycles). Topic edges never change the tree.
- The active topic exists in the project.
- Every referenced topic, page, and edge exists.
- Page `identityKey` values are unique within a project.
- The origin topic is never deleted.
- Re-rooting cannot change `originTopicId`.
- A project has exactly one schema version.
- Extracted content is present only when extraction state is `complete`.

## Validation And Migration

1. Parse JSON without accepting duplicate object keys.
2. Reject unsupported future schema versions with `schema_unsupported`.
3. Migrate older versions through explicit sequential migrations.
4. Validate structural types and required fields.
5. Validate all graph and navigation invariants.
6. Recalculate derived drift values instead of trusting imported values.

Unknown optional fields are preserved only when the reader and writer use the
same schema version.

## Save And Recovery

- The browser writes user-selected files through the File System Access API,
  whose writable stream commits only on close, or through a download
  fallback. After a successful write it acknowledges the saved revision to the
  service ([ADR 0009](adr/0009-live-project-state-and-recovery.md)).
- Files the service writes itself (recovery snapshots) use a temporary file
  and rename.
- Recovery journals live under local application data, keyed by project ID.
  They hold per-mutation deltas plus a full snapshot written every 200 deltas
  and at each acknowledged save.
- Closing a project with unsaved changes requires explicit confirmation.
- A recovered project remains marked dirty until the user saves it.
- Projects containing embedded Markdown display a size warning when the
  document exceeds the configured threshold.
