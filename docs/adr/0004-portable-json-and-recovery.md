# 0004: Portable JSON And Local Recovery

- Status: Accepted; refined by [0009](0009-live-project-state-and-recovery.md)
- Date: 2026-12-04

## Context

The user wants inspectable, portable projects and multiple open tabs without
losing work after an interruption.

## Decision

Use one versioned JSON document per project. User-selected files are saved
explicitly. Local recovery journals remain under application data and are
separate from portable project files.

## Consequences

- Projects contain graph state and extracted Markdown in one file.
- Large projects can produce large JSON documents.
- Schema validation and migration are required before opening files.
- Recovery reduces data loss without continuously overwriting user files.
