# 0002: Asynchronous Jobs And SSE

- Status: Accepted
- Date: 2026-12-04

## Context

OpenSERP searches and extraction can take several seconds. A blocking HTTP
request provides weak progress feedback and poor cancellation behavior.

## Decision

Expansion and extraction requests create jobs and return `202`. The C++ service
publishes ordered workspace events through one authenticated SSE stream.

## Consequences

- The UI remains responsive during long searches.
- Job state, cancellation, failure, and partial results have explicit models.
- The backend needs job tracking and event routing.
- SSE reconnect behavior must reload snapshots because durable event replay is
  not provided in v1.
