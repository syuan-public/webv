# 0001: Local C++ Service And Browser UI

- Status: Accepted
- Date: 2026-12-04

## Context

The user is most familiar with C++ and wants to retain control of the core
implementation. The graph experience requires substantial browser interaction
and visualization work where TypeScript has stronger ecosystem support.

## Decision

Use a C++20 local service for OpenSERP access, domain logic, jobs, scoring,
persistence, and SSE. Use React and TypeScript for presentation. The C++ service
serves the production frontend and opens it in the default browser.

## Consequences

- Domain and backend behavior remain in C++.
- Graph interaction benefits from Cytoscape.js and the browser ecosystem.
- A stable HTTP and SSE contract separates the two languages.
- The user must review both C++ and TypeScript changes.
- A Linux backend container can serve the same API and web build under an
  explicit local packaging contract.
