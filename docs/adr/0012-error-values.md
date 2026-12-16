# 0012: Errors As Values

- Status: Accepted
- Date: 2026-12-12

## Context

Documents mixed `Result<T, E>` returns with "catch parse exceptions" and
"any stage throws".

## Decision

- First-party code does not throw. Fallible functions return
  `Result<T, Error>` (or `std::expected` where the toolchain supports it).
- Library calls use non-throwing forms: `nlohmann::json::parse` with
  exceptions disabled, `std::from_chars` instead of `std::stoi`, and
  cpp-httplib result values.
- Where a dependency can only signal failure by throwing, the adapter that
  calls it catches locally and returns an error value.
- Each thread entry point (HTTP handler, job worker, strand task) has one
  catch-all safety net that maps an escaped exception (for example
  `std::bad_alloc`) to `internal_error` and logs it. It is not a control-flow
  mechanism.

## Consequences

- Failure is visible in every signature and testable without exception paths.
- Exceptions remain enabled in the build because the standard library and
  test framework use them.
