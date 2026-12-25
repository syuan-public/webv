# Chapter 2: Environment And Smoke Tests

## Goal

Prove that the tools needed by this project already work before creating
application code.

The project has two targets, the Docker image and Windows x64
([ADR 0015](../adr/0015-target-platforms.md)), and both need to work before you
continue:

- Steps 2.1 to 2.6 prepare the Windows build, in Windows PowerShell.
- Step 2.7 prepares the Docker build. Its commands are the same in PowerShell
  and a Linux shell, and it needs no local compiler.
- [Linux Without Docker](#linux-without-docker-optional) is an optional
  convenience for editing on a Linux host. It proves nothing about the targets.

Record the host and shell with each result.

## Step 2.1: Open The Project

```powershell
Set-Location 'D:\Dev_Spaces\webv'
Get-Location
git status --short --branch
```

Expected result:

```text
Path
----
D:\Dev_Spaces\webv

## No commits yet on main
```

Untracked control-pack files are possible before the first commit. If there are
unexpected modified files, inspect them before continuing:

```powershell
git status --short
git diff
```

Do not discard changes until you know who made them.

## Step 2.2: Check Visual Studio C++

```powershell
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vs = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath).Trim()
$vs
Test-Path -LiteralPath $vs
```

Expected result on this machine:

```text
D:\Microsoft Visual Studio\2022\Community
True
```

An empty `$vs` or `False` means the C++ workload is unavailable. Open Visual
Studio Installer, modify Visual Studio 2022 Community, and install
"Desktop development with C++".

## Step 2.3: Check CMake And Ninja

```powershell
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninja = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
& $cmake --version
& $ninja --version
```

Expected result:

```text
cmake version <version number>
<ninja version number>
```

The exact versions do not need to match this manual. Both commands must exit
successfully.

## Step 2.4: Check The Compiler

```powershell
$vcTools = Join-Path $vs 'VC\Tools\MSVC'
$toolset = Get-ChildItem -LiteralPath $vcTools -Directory | Sort-Object Name -Descending | Select-Object -First 1
$cl = Join-Path $toolset.FullName 'bin\Hostx64\x64\cl.exe'
Test-Path -LiteralPath $cl
& $cl 2>&1 | Select-Object -First 3
```

Expected result:

```text
True
usage: cl [ option... ] filename... [ /link linkoption... ]
Microsoft (R) C/C++ Optimizing Compiler Version <version>
```

## Step 2.5: Check vcpkg

```powershell
& 'C:\vcpkg\vcpkg.exe' version
```

Expected result begins with:

```text
vcpkg package management program version
```

The control pack requires ports including:

- `cpp-httplib`
- `nlohmann-json`
- `utf8proc`
- `curl`
- `gtest`

They do not all need to be installed globally. Stage 1 adds the exact vcpkg
manifest, and vcpkg installs only the dependencies declared by the project.

## Step 2.6: Check Node And npm

```powershell
node --version
npm --version
```

Expected result:

```text
v<major>.<minor>.<patch>
<major>.<minor>.<patch>
```

Node.js 18 or newer is required. The current machine has a newer version.

## Step 2.7: Check Docker, The Test Image, And The Backend Image

```powershell
docker version
docker compose version
docker compose config --quiet
docker compose run --rm --build tests
docker compose build backend
```

Expected:

- Docker and Docker Compose v2 run from the host shell. On Windows, use Docker
  Desktop from PowerShell.
- `docker compose config --quiet` exits successfully.
- `docker compose run --rm --build tests` compiles the test suite inside Docker
  and ends with `100% tests passed`. The first run also compiles the vcpkg
  dependencies, which takes several minutes.
- `docker compose build backend` builds `webv-backend:local` from the root
  `Dockerfile`, `docker-compose.yml`, and `.dockerignore`.
- The Docker build uses the `docker-linux-x64-release` CMake preset and verifies
  the install tree before the image is accepted.

The backend image contract is:

- Linux x64 runtime with the CMake install tree under `/opt/webv`.
- `bin/webv`, `lib/libwebv_core.so`, and optional `share/webv/web` assets.
- vcpkg dependencies built with the static `x64-linux-static` triplet; the
  runtime image contains no vcpkg tree.
- Runtime user `10001:10001`, not root.
- Compose read-only root filesystem with only the `webv-data` volume at
  `/var/lib/webv` and a small `/tmp` tmpfs writable.
- `XDG_DATA_HOME=/var/lib/webv`.
- Internal bind `0.0.0.0:7080` only through the image command
  `--bind 0.0.0.0 --port 7080 --no-browser`.
- Host publication `127.0.0.1:${WEBV_PORT:-7080}:7080`.
- OpenSERP from `WEBV_OPENSERP_BASE_URL`, defaulting in Compose to
  `http://host.docker.internal:7000`.

`WEBV_OPENSERP_BASE_URL=http://host.docker.internal:7000` means the Docker host
used by that Compose invocation. It does not identify a Docker Desktop instance
on another machine; set a reachable base URL instead.

The health check expects `http://127.0.0.1:7080/api/health`, which the service
now answers. This step accepts test, image build, and install evidence only. Do
not treat `docker compose up` or a health status as browser-facing acceptance:
that also needs the sign-in of
[Checkpoint 1.4](04-stage-1-build-skeleton.md#checkpoint-14-local-session-boundary).

Two optional services run the other Linux checks of the CI pipeline:

```powershell
docker compose run --rm --build sanitizers
docker compose run --rm --build analysis
```

To reformat the C++ files with the version that CI uses, run this in a Linux
shell from the repository root, after building the `analysis` image:

```bash
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/work" -w /work webv-analysis:local \
    sh -c "find src tests \\( -name '*.cpp' -o -name '*.hpp' \\) -exec clang-format -i {} +"
```

## Step 2.8: Check External OpenSERP Container

```powershell
docker ps --filter 'name=serp' --format 'table {{.Names}}\t{{.Image}}\t{{.Ports}}\t{{.Status}}'
```

Expected result:

```text
NAMES   IMAGE             PORTS                      STATUS
serp    karust/openserp   127.0.0.1:7000->7000/tcp   Up ... (healthy)
```

If the container is missing, start it from PowerShell:

```powershell
docker start serp
```

If no container named `serp` exists, create the expected local container:

```powershell
docker run -d --name serp --init -p 127.0.0.1:7000:7000 karust/openserp serve -a 0.0.0.0 -p 7000
```

Do not use WSL to run these Docker commands. The working integration on this
host is the Docker Desktop CLI available in Windows PowerShell.

## Step 2.9: Check OpenSERP Health

```powershell
$health = Invoke-RestMethod -Uri 'http://127.0.0.1:7000/health' -TimeoutSec 15
$health.status
$health.engines | Select-Object name,status,initialized | Format-Table
```

Expected result:

```text
healthy

name        status initialized
----        ------ -----------
google      ready          True
yandex      ready          True
baidu       ready          True
bing        ready          True
duckduckgo  ready          True
ecosia      ready          True
```

## Step 2.10: Run A Search Smoke Test

```powershell
$text = [uri]::EscapeDataString('C++ web scraping')
$uri = "http://127.0.0.1:7000/mega/search?text=$text&engines=google,bing,duckduckgo&mode=balanced&limit=5&format=json"
$search = Invoke-RestMethod -Uri $uri -TimeoutSec 90
$search.query.text
$search.meta.took_ms
$search.results |
    Select-Object rank,type,engine,title,domain -First 5 |
    Format-Table -AutoSize
```

Success conditions:

- `query.text` is `C++ web scraping`.
- `meta.took_ms` is a number.
- At least one `organic` result is returned.
- Each result has an engine and rank.

Searches can take several seconds. A timeout is not automatically a programming
error. Check OpenSERP health first.

## Step 2.11: Run An Extraction Smoke Test

```powershell
$url = [uri]::EscapeDataString('https://example.com')
$extracted = Invoke-RestMethod -Uri "http://127.0.0.1:7000/extract?url=$url&format=json&mode=auto" -TimeoutSec 90
$extracted.title
$extracted.meta.mode_used
$extracted.text.Substring(0, [Math]::Min(120, $extracted.text.Length))
```

Expected result includes:

```text
Example Domain
<a mode such as fast or rendered>
<the beginning of the extracted page text>
```

## Step 2.12: Record Evidence

Copy this into your learning journal:

```text
Date:
OpenSERP status:
Engines ready:
Search query:
Organic result count:
Extraction title:
Extraction mode:
Unexpected observations:
```

## Linux Without Docker (Optional)

Use this on a local or remote Linux host for quick builds, debugging, sanitizers,
and coverage while editing. Verify the result with the Docker `tests` service
afterwards: the native build uses other library versions and linkage than the
image. Run these commands from the repository root:

```bash
gcc --version
g++ --version
cmake --version
ninja --version
git --version
node --version
npm --version
```

On Ubuntu or Debian, install missing build tools with:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build git curl zip unzip tar pkg-config
```

Bootstrap vcpkg once, then install the manifest for the native Linux triplet:

```bash
if [ ! -d "$HOME/vcpkg/.git" ]; then
    git clone https://github.com/microsoft/vcpkg.git "$HOME/vcpkg"
fi
"$HOME/vcpkg/bootstrap-vcpkg.sh" -disableMetrics
"$HOME/vcpkg/vcpkg" install --triplet x64-linux
```

For a lightweight Linux development host, the Ubuntu/Debian packages
`libcpp-httplib-dev`, `nlohmann-json3-dev`, `libcurl4-openssl-dev`,
`libutf8proc-dev`, `libgtest-dev`, and `pkg-config` are also supported. CMake
uses vcpkg package configs first, then pkg-config or the built-in CURL module.
The Windows and Docker builds always use vcpkg.

```bash
sudo apt-get install -y \
    libcpp-httplib-dev \
    nlohmann-json3-dev \
    libcurl4-openssl-dev \
    libutf8proc-dev \
    libgtest-dev
```

Run the native Debug and Release tracks from the repository root:

```bash
cmake --preset linux-x64-gcc-debug
cmake --build --preset linux-x64-gcc-debug
ctest --preset linux-x64-gcc-debug --output-on-failure

cmake --preset linux-x64-gcc-release -DBUILD_TESTING=ON
cmake --build --preset linux-x64-gcc-release
ctest --preset linux-x64-gcc-release --output-on-failure
```

To clean the build completely, delete the generated `out/` directory from the
repository root, then configure again. This removes every preset's build and
install trees. Do this after a failed configure, or after moving or copying the
repository, because `out/` caches tool paths and absolute source paths.

```bash
rm -rf out
```

Set `WEBV_OPENSERP_BASE_URL` to the URL reachable from this host:

```bash
export WEBV_OPENSERP_BASE_URL='http://127.0.0.1:7000'
curl --fail --silent --show-error "$WEBV_OPENSERP_BASE_URL/health"
```

Use `127.0.0.1:7000` only when OpenSERP runs on that same Linux host. A remote
Linux host cannot use `127.0.0.1` to reach a Docker Desktop OpenSERP instance on
another machine. In that case, run OpenSERP locally or set a reachable URL:

```bash
export WEBV_OPENSERP_BASE_URL='http://<reachable-openserp-host>:7000'
curl --fail --silent --show-error "$WEBV_OPENSERP_BASE_URL/health"
```

## Troubleshooting

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| Docker is unavailable in the selected shell | Docker integration differs by environment | On Windows use PowerShell with Docker Desktop; on Linux use the Docker host shell |
| Linux cannot find `gcc`, `g++`, `cmake`, or `ninja` | Native Linux toolchain is incomplete | Install the packages in Linux Without Docker, or use the Docker `tests` service |
| vcpkg manifest install fails on Linux | vcpkg bootstrap or `x64-linux` install is incomplete | Re-run bootstrap, then run `"$HOME/vcpkg/vcpkg" install --triplet x64-linux` from the repository root |
| CMake cannot find `httplib`, `CURL`, or `utf8proc` on Linux | The chosen Linux package source is incomplete | Install the distro packages above or use the vcpkg `x64-linux` manifest |
| OpenSERP health is refused although it runs on another machine | `127.0.0.1` always means the current host | Run OpenSERP locally or set `WEBV_OPENSERP_BASE_URL` to a reachable host |
| Release tests cannot find a test preset | CMake is outside the repository or the preset file is stale | Use `ctest --preset x64-release --output-on-failure` on Windows |
| `docker compose config` fails | Compose file, environment interpolation, or working directory is wrong | Run from the repository root and inspect the first reported line |
| Backend image build cannot find the preset | Docker is using the wrong build context or CMake preset | Confirm root `Dockerfile`, `.dockerignore`, and `docker-linux-x64-release` exist |
| The `tests` container reports an old result | The image was not rebuilt after an edit | Keep `--build` in `docker compose run --rm --build tests` |
| Backend image is not healthy | The service failed to start or is not listening on port `7080` | Check `docker compose logs --tail 100 backend` |
| `docker ps` shows no `serp` | Container stopped or different name | Run `docker ps -a`, then `docker start <name>` |
| `/health` refuses connection | Port mapping or container is down | Check `docker ps` and `docker logs --tail 100 serp` |
| Health has engines not `ready` | Engine initialization or network problem | Restart the container and repeated the health step |
| Search returns `503` or timeout | Browser engine failure, proxy issue, or rate limiting | Retry once, inspect the body, and check `docker logs` |
| Extraction returns Google verification text | The selected URL is a Google redirect | Use a direct URL; webv must not extract redirect-only pages |
| `vswhere` is missing | Visual Studio Installer is unavailable | Install Visual Studio Build Tools |
| `$vs` is empty | C++ workload is missing | Add "Desktop development with C++" |

## Gate

Do not continue until both targets are ready.

Windows:

- Visual Studio, CMake, Ninja, and the compiler are found.
- vcpkg runs.
- Node and npm run.

Docker:

- `docker compose config --quiet` succeeds.
- `docker compose run --rm --build tests` passes.
- `docker compose build backend` completes its install-tree and loader checks.

OpenSERP:

- OpenSERP reports healthy.
- The live search returns at least one organic result.
- The live extraction returns content from `example.com`.

Linux Without Docker has no gate. If you use it, `cmake`, build, and `ctest` with
the `linux-x64-gcc-debug` preset should succeed on that host.
