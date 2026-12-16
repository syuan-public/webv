# 0005: Drift Scoring

- Status: Accepted; hop definition clarified by [0013](0013-drift-hops-are-tree-depth.md)
- Date: 2026-12-04

## Context

The user wants to know how far exploration has moved from the original topic.
Hop count alone ignores semantic movement, while similarity alone ignores how
the user reached the current topic.

## Decision

Combine navigation hops from the immutable origin with lexical similarity:

```text
drift = 100 * (0.6 * hops / (hops + 3) + 0.4 * (1 - similarity))
```

V1 uses Unicode-aware tokens and character n-grams behind a
`RelevanceScorer` port.

## Consequences

- Re-rooting does not reset distance from the origin.
- The score remains explainable through hop count and similarity.
- Multilingual text receives best-effort lexical scoring.
- Future embedding or LLM scoring can replace the scorer without changing graph
  semantics.
