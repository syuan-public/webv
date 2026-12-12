# webv

`webv` is a local research workbench for exploring search topics as a
rabbit-hole graph. It uses a C++20 service to communicate with OpenSERP and a
React/TypeScript browser interface to visualize topics, search results,
relationships, and exploration distance.

The project is currently in the design and control phase. Application code is
added only after the contracts and acceptance criteria in this control pack are
accepted.

## Backend Container

The backend has a Linux x64 Docker build path even while the service entry point
is still a stub. The image is assembled from the CMake install tree, uses
statically linked vcpkg dependencies, runs as a non-root user, and publishes its
port on host loopback only.

```powershell
docker compose config --quiet
docker compose build backend
```

The container contract is:

- Host endpoint: `http://127.0.0.1:7080`.
- Container bind: `0.0.0.0:7080` with `--no-browser`.
- OpenSERP: `WEBV_OPENSERP_BASE_URL`, defaulting to
  `http://host.docker.internal:7000`.
- Recovery data: the `webv-data` volume mounted at `/var/lib/webv`.

Until Stage 1 implements the documented startup-secret exchange, the image is a
build and install acceptance target rather than a browser-ready service.

## Control Pack

- [Architecture](docs/architecture.md)
- [Code flow](docs/code-flow.md)
- [HTTP and SSE API](docs/api.md)
- [Portable project format](docs/project-format.md)
- [Implementation plan](docs/implementation-plan.md)
- [Learning manual](docs/manual/README.md)
- [Architecture decisions](docs/adr/README.md)
- [AI-assisted development rules](AGENTS.md)

## Development Platforms

Windows desktop development is supported through the MSVC/Ninja presets. Native
Linux and remote Linux development use the GCC or Clang Ninja presets and run
the same CTest suite.

```bash
cmake --preset linux-x64-gcc-debug
cmake --build --preset linux-x64-gcc-debug
ctest --preset linux-x64-gcc-debug --output-on-failure
```

The environment setup and remote OpenSERP addressing details are in
[Chapter 2](docs/manual/02-environment.md).

## Product Direction

- Windows desktop and Linux development builds for a single-user application.
- Configurable OpenSERP server, search engines, language, region, and limits.
- User-triggered topic expansion rather than background crawling.
- Topic and result graph with manual re-rooting.
- Drift score based on navigation hops and lexical similarity.
- On-demand page extraction to Markdown.
- Portable JSON projects with local crash recovery.
- Future LLM research and MCP support behind a dedicated facade.

## Current Gate

No implementation begins until the project schema, API contract, code-flow
responsibilities, and first vertical-slice acceptance criteria have been
reviewed.
