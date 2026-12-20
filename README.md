# webv

`webv` is a local research workbench for exploring search topics as a
rabbit-hole graph. It is designed around a C++20 service that communicates with
OpenSERP and a React/TypeScript browser interface that visualizes topics, search
results, relationships, and exploration distance.

The project is in early development. The contracts (Stage 0) are accepted, and
the build skeleton (Stage 1) is in progress. Today the service starts, parses its
command-line options, and answers `GET /api/health`. OpenSERP communication, the
topic graph, and the browser interface are not implemented yet.

## Backend Container

The backend has a Linux x64 Docker build path. The image is assembled from the CMake install tree, uses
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

The image is not a browser-ready service yet: the service implements neither the
documented startup-secret exchange nor a web interface.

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

## Release Build, Install, And Run

Run these commands from the repository root. The release presets turn tests off;
[Chapter 10](docs/manual/10-release-and-next-steps.md) covers testing a release
build.

### Linux

Install the tools and libraries (Ubuntu or Debian):

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config \
    libcpp-httplib-dev nlohmann-json3-dev libcurl4-openssl-dev libutf8proc-dev
```

To take the libraries from vcpkg instead, see
[Chapter 2](docs/manual/02-environment.md).

Build and install:

```bash
cmake --preset linux-x64-gcc-release
cmake --build --preset linux-x64-gcc-release
cmake --install out/build/linux-x64-gcc-release
```

For Clang, replace `gcc` with `clang` in the preset name and build path.

### Windows

Use a Visual Studio x64 developer shell, so that `cl.exe`, CMake, and Ninja are
available. Install the libraries with vcpkg, then build and install:

```powershell
C:\vcpkg\vcpkg.exe install --triplet x64-windows
cmake --preset x64-release
cmake --build --preset x64-release
cmake --install out/build/x64-release
```

### Install Location

By default, the release presets install into the repository root: the executable
goes to `bin/`, and the libraries go to `bin/` or `lib/`. To install elsewhere,
pass `--prefix`:

```bash
cmake --install out/build/linux-x64-gcc-release --prefix "$HOME/.local"
```

The installed Linux executable finds `libwebv_core.so` in the `lib/` directory
next to its `bin/`, so keep the two together.

### Run

```bash
./bin/webv --port 7311        # Linux
```

```powershell
.\bin\webv.exe --port 7311    # Windows
```

The service listens on `127.0.0.1` only. Without `--port`, it picks a free port
and prints the address. Stop it with `Ctrl+C`. To check that it is up, open
`http://127.0.0.1:7311/api/health`. Run with `--help` to list all options.

The service currently provides only the health endpoint: there is no web
interface yet, and no browser is opened.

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

Stage 1 is approved and in progress. Code for Stage 2 or later is added only when
that stage is explicitly requested. See the
[implementation plan](docs/implementation-plan.md) for the stages and
[AGENTS.md](AGENTS.md) for the working rules.
