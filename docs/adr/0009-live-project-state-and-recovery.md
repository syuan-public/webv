# 0009: Live Project State, Recovery Journal, And Save Acknowledgement

- Status: Accepted
- Date: 2026-12-12
- Refines: [0004](0004-portable-json-and-recovery.md)

## Context

Several documents required the service to "persist" the graph after each
mutation without naming a store, while ADR 0004 defines only user-saved files
and a recovery journal. Browser saves cannot use temporary-file-and-rename,
and the service had no way to learn that a save succeeded, so recovery data
could never be cleared. Full snapshots per mutation, and full snapshots on
every reconnect, scale poorly with embedded Markdown.

## Decision

- The authoritative state of an open project lives in service memory. There
  is no hidden server-side project store. "Persist" in this repository means
  "append to the recovery journal".
- Every applied mutation appends a delta (the mutation's patch and the new
  project revision) to the project's recovery journal before its event is
  published.
- After 200 deltas, and after each acknowledged save, the journal writes one
  full snapshot atomically and discards older entries.
- The browser saves user-selected files through the File System Access API,
  whose writable stream commits only on close, or through a download fallback.
  The temporary-file-and-rename rule applies only to files the service itself
  writes (journal and snapshots).
- After a successful save the browser calls
  `POST /api/projects/{projectId}/saved` with the saved `projectRevision`. The
  service compacts the journal to that revision and marks the project clean if
  no later revision exists.
- Project snapshots omit extracted Markdown bodies. Page content is read with
  `GET /api/projects/{projectId}/pages/{pageId}/content`. Portable export still
  embeds content.

## Consequences

- A crash loses nothing that reached the journal; a save is the user's act.
- A browser that saves but crashes before acknowledging sees a recovery offer
  for work already saved; this is harmless.
- Reconnect cost no longer scales with extracted content.
