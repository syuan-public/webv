# webv

[![CI](https://github.com/syuan-public/webv/actions/workflows/ci.yml/badge.svg)](https://github.com/syuan-public/webv/actions/workflows/ci.yml)

`webv` is a local research workbench for exploring search topics as a
rabbit-hole graph. It is designed around a C++20 service that communicates with
OpenSERP and a React/TypeScript browser interface that visualizes topics, search
results, relationships, and exploration distance.

The project is in early development. The contracts (Stage 0) are accepted, and
the build skeleton (Stage 1) is in progress. Today the service starts, parses its
command-line options, and answers `GET /api/health`. OpenSERP communication, the
topic graph, and the browser interface are not implemented yet.

## Target Platforms

| Platform | Role | How it is tested |
| --- | --- | --- |
| Docker (Linux x64 image) | Target | `docker compose run --rm --build tests` |
| Windows x64 (MSVC) | Target | `ctest --preset x64-debug --output-on-failure` |
| Linux without Docker | Development convenience | `ctest --preset linux-x64-gcc-debug --output-on-failure` |

A change is verified when it passes on both targets. A native Linux run is a
quick check while editing and does not replace either one
([ADR 0015](docs/adr/0015-target-platforms.md)). GitHub Actions runs both on
every push, together with the checks below.

## Docker

These commands are the same in PowerShell and a Linux shell. Only Docker with
Compose v2 is needed; the compiler and libraries are inside the build.

Run the test suite, then build the backend image:

```powershell
docker compose run --rm --build tests
docker compose build backend
```

The `tests` service compiles the suite with the compiler, static libraries, and
Release options of the shipped image. The first build also compiles the vcpkg
dependencies, which takes several minutes; later builds reuse them.

Two more services run the other CI checks: the suite with AddressSanitizer and
UndefinedBehaviorSanitizer, and formatting, linting, and static analysis:

```powershell
docker compose run --rm --build sanitizers
docker compose run --rm --build analysis
```

Start the service, check it, and stop it:

```powershell
docker compose up -d backend
docker compose ps backend
docker compose down
```

The image is assembled from the CMake install tree and runs as a non-root user.
The container contract is:

- Host endpoint: `http://127.0.0.1:7080`, on host loopback only.
- Container bind: `0.0.0.0:7080` with `--no-browser`.
- OpenSERP: `WEBV_OPENSERP_BASE_URL`, defaulting to
  `http://host.docker.internal:7000`.
- Recovery data: the `webv-data` volume mounted at `/var/lib/webv`.

`docker compose logs backend` shows a sign-in link, which works once and for
5 minutes after the start. For a new link, restart the service. The image has no
web interface yet, so the link leads to an empty page.

## Windows

Install the libraries with vcpkg once, from the repository root:

```powershell
C:\vcpkg\vcpkg.exe install --triplet x64-windows
```

### Visual Studio

1. Open the repository with **File > Open > Folder**.
2. Select the configure preset **Windows x64-Debug** and wait for
   CMake to finish.
3. Build with **Build > Build All**.
4. Run the tests from **Test > Test Explorer**.
5. Select `webv.exe` as the startup item and press `Ctrl+F5` to run it.

The commands below also work in the Visual Studio terminal (**View > Terminal**),
without the environment step.

### PowerShell

Load the Visual Studio x64 environment, so that `cl.exe`, CMake, and Ninja are
available:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
```

Build, test, and run:

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --preset x64-debug --output-on-failure
.\out\build\x64-debug\webv.exe --port 7311 --resource-root resources/dev
```

### Release Build

Build and install a release, then run it:

```powershell
cmake --preset x64-release
cmake --build --preset x64-release
cmake --install out/build/x64-release
.\bin\webv.exe --port 7311 --no-browser
```

The release preset installs into the repository root: `webv.exe` and its DLLs go
to `bin\`. To install elsewhere, pass `--prefix <dir>` to `cmake --install`. It
also turns tests off; [Chapter 10](docs/manual/10-release-and-next-steps.md)
covers testing a release build.

The service listens on `127.0.0.1` only. Without `--port`, it picks a free port
and prints the address. It then opens the browser and signs it in; with
`--no-browser` it prints a sign-in link instead, which works once and for
5 minutes. Stop it with `Ctrl+C`. To check that it is up, open
`http://127.0.0.1:7311/api/health`. Run with `--help` to list all options.

## Linux Without Docker

This is for editing and debugging on a Linux host; it is not a release target.
On Ubuntu or Debian:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config \
    libcpp-httplib-dev nlohmann-json3-dev libcurl4-openssl-dev \
    libutf8proc-dev libgtest-dev
cmake --preset linux-x64-gcc-debug
cmake --build --preset linux-x64-gcc-debug
ctest --preset linux-x64-gcc-debug --output-on-failure
./out/build/linux-x64-gcc-debug/webv --port 7311 --resource-root resources/dev
```

[Chapter 2](docs/manual/02-environment.md) covers vcpkg on Linux, Clang, and
OpenSERP addressing.

## Control Pack

- [Architecture](docs/architecture.md)
- [Code flow](docs/code-flow.md)
- [HTTP and SSE API](docs/api.md)
- [Portable project format](docs/project-format.md)
- [Implementation plan](docs/implementation-plan.md)
- [Learning manual](docs/manual/README.md)
- [Architecture decisions](docs/adr/README.md)
- [AI-assisted development rules](AGENTS.md)

## Product Direction

- A Docker image and a Windows desktop build of a single-user application.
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
