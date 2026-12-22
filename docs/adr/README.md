# Architecture Decision Records

Architecture decisions are recorded here before dependent implementation is
accepted.

- [0001 - Local C++ service and browser UI](0001-local-cpp-service-and-web-ui.md)
- [0002 - Asynchronous jobs and SSE](0002-asynchronous-jobs-and-sse.md)
- [0003 - Page identity and Google redirects](0003-page-identity-and-google-redirects.md)
- [0004 - Portable JSON with local recovery](0004-portable-json-and-recovery.md)
- [0005 - Drift scoring](0005-drift-scoring.md)
- [0006 - First-party shared libraries](0006-first-party-shared-libraries.md)
- [0007 - Backend container packaging](0007-backend-container-packaging.md)
- [0008 - Session launch and local request hardening](0008-session-launch-and-local-hardening.md)
- [0009 - Live project state, recovery journal, and save acknowledgement](0009-live-project-state-and-recovery.md)
- [0010 - One mutation strand per project](0010-project-mutation-strand.md)
- [0011 - Search engine tiers and languages](0011-engine-tiers-and-languages.md)
- [0012 - Errors as values](0012-error-values.md)
- [0013 - Drift hops are topic-tree depth](0013-drift-hops-are-tree-depth.md)
- [0014 - Single dependency manifest and build identity](0014-single-dependency-manifest-and-build-identity.md)
- [0015 - Target platforms](0015-target-platforms.md)

## Decision Process

1. Add a new sequential ADR for changed architecture.
2. Describe context, decision, alternatives, and consequences.
3. Do not rewrite an accepted ADR to hide history.
4. Supersede an accepted ADR with a new one when the decision changes.
