# 0010: One Mutation Strand Per Project

- Status: Accepted
- Date: 2026-12-12

## Context

Expansions take seconds and can finish concurrently with each other and with
user commands. The thread model was left open ("mutex or another documented
strategy"), event revision ordering was undefined for events that do not
mutate the graph, and optimistic-concurrency tokens were applied
inconsistently.

## Decision

- Each open project owns one serial mutation strand. OpenSERP calls run on a
  shared worker pool and post their results to the owning strand. On the
  strand, in order: graph mutation, revision increment, journal append, SSE
  publish.
- Events that do not mutate the graph (`queued`, `started`, `progress`,
  `failed`, `cancelled`) carry the current `projectRevision` without
  incrementing it. Per project, events are published in strand order.
- At most 2 expansion jobs per project are `running`; further jobs stay
  `queued` in submission order.
- `expectedProjectRevision` is required only for commands that change or
  remove existing state (re-root, rename, settings update, and future
  deletions). Additive commands (expansion, extraction, manual topic creation)
  do not carry it; their results merge in strand order.

## Consequences

- No graph lock is needed outside the strand.
- Two additive commands never conflict; a stale structural command returns
  `409 conflict`.
- The running limit caps load on OpenSERP from one project.
