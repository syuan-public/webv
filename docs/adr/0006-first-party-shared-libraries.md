# 0006: First-Party Shared Libraries

- Status: Accepted
- Date: 2026-12-07

## Context

The initial build plan described `webv_core` as a static library. Preferring
shared libraries for linkable code built in this repository keeps binary
boundaries explicit, reduces relinking when only the core changes, and exercises
the same runtime deployment path that future first-party libraries will use.

The current product is a single-user application shipped as one service. It
does not yet need independently replaceable modules, plugins, or a stable C++
ABI.

## Decision

Linkable libraries built in this repository are shared libraries by default.
Each such target declares `SHARED` explicitly rather than relying on a global
`BUILD_SHARED_LIBS` setting.

The initial binary split is:

```text
webv_core        shared library containing API/application/infrastructure code
webv             executable containing main.cpp and the composition root
webv_tests       test executable linking to webv_core
```

`webv_core` is one shared library in v1. The `domain`, `application`, and
`infrastructure` module boundaries remain source-level boundaries inside
`webv_core`; they do not become separate runtime libraries.

The shared library uses generated export macros and hidden default symbol
visibility. Only symbols required by `webv` and `webv_tests` are exported.
Tests link against the same `webv_core` target used by the executable.

The executable and its shared libraries are deployed as one versioned runtime
bundle. Release acceptance must launch that bundle from a clean directory with
no reliance on build-tree paths.

Shared linkage is a static import dependency, not runtime plugin discovery.
`webv` loads `webv_core` at process startup through the platform loader; it does
not search for, select, or hot-swap library variants at runtime.

This decision does not establish a public SDK or a stable binary ABI.

## Alternatives Considered

- Keep one static library for simpler local deployment.
- Build separate shared libraries for `domain`, `application`, and
  `infrastructure`.
- Make `webv_core` a public, ABI-stable SDK.

Static linkage is simpler, but it postpones the runtime-linking problems until
another library needs a binary boundary. Per-module shared libraries add
export surfaces and loader complexity before those modules have independent
deployment requirements. A public ABI would require a separate contract,
support policy, and likely a narrower C interface.

## Consequences

- Windows releases contain `webv_core.dll`; Linux releases contain the
  corresponding shared object.
- Every exported boundary must be deliberate.
- Compiler, C++ runtime, standard-library, and third-party dependency
  compatibility must be consistent across the executable and `webv_core`.
- The runtime bundle must include `webv_core` and required third-party runtime
  artifacts.
- Automated tests and release acceptance must fail clearly when a shared
  library cannot be found or an export is missing.
- Internal C++ interfaces may change between application versions. No ABI
  compatibility promise exists until a later ADR defines one.
- Adding another first-party shared library requires a target-level reason and
  corresponding bundle and test updates.
- Shared linkage does not enable hot reload, plugins, or module replacement.
