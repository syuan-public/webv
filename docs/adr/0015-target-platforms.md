# 0015: Target Platforms

- Status: Accepted
- Date: 2026-12-22

## Context

webv is meant to run as the Docker image and as a Windows desktop program. The
documents nevertheless treated native Linux as an equal platform, and most
verification ran there: the image build compiled no tests, and the tests that
start the `webv` executable were compiled only on Linux. A passing native Linux
run used other library versions, linkage, and build options than the image, and
said nothing about Windows.

## Decision

- The targets are the Linux x64 Docker image and Windows x64 built with MSVC. A
  stage gate or release needs both to pass.
- Native Linux is a development convenience. Its presets stay, but its results
  are not acceptance evidence.
- The Dockerfile has a `test` stage that builds the suite from the same
  dependency stage and Release options as the shipped image. The Compose service
  `tests` runs it and is not started by `docker compose up`.
- Tests run on both targets unless they check something that exists on only one.
- Checks of the Compose file and the built image run from any host that has
  CMake and the Docker CLI, including Windows.

## Alternatives Considered

- Running the suite inside the backend image build: rejected because every image
  build would then compile and run the tests.
- Removing the native Linux presets: rejected because they give a faster edit
  and debug loop, and sanitizers and coverage, on a Linux host.

## Consequences

- The Docker target can be tested from any host with Docker, without a local
  compiler. Windows still needs a Windows host.
- The test image is separate from the backend image, so the runtime image still
  contains no compiler, tests, or build tree.
