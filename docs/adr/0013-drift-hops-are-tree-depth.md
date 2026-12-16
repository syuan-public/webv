# 0013: Drift Hops Are Topic-Tree Depth

- Status: Accepted
- Date: 2026-12-12
- Clarifies: [0005](0005-drift-scoring.md)

## Context

ADR 0005 says "navigation hops from the immutable origin". Documents used
navigation depth, tree depth, and re-root path length interchangeably. Manual
edges can link arbitrary topics, so path-based hops could depend on history or
loop. Import recalculates drift, which requires a deterministic definition.

## Decision

- `hops` is the depth of a topic in the parent tree formed by
  `parentTopicId`, with the origin at depth 0.
- Navigation history and re-root events never change hops.
- Manual and suggested topic edges never change `parentTopicId` and do not
  count toward hops. The parent tree cannot contain cycles.

## Consequences

- Drift is a pure function of the tree and the scorer, and recalculation on
  import is deterministic.
- Re-rooting still does not reset drift (ADR 0005).
