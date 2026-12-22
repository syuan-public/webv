ARG UBUNTU_VERSION=24.04

FROM ubuntu:${UBUNTU_VERSION} AS dependencies

ARG VCPKG_SHA512=69868686ebd22008b78cbb6f241d117658dd0b801280f848d71aa88ee95d5dab2f98247754e8c68bd9f6bed1196ac958f0df5fbcdcd5a25ca43053213ad530ae
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install --yes --no-install-recommends \
        build-essential \
        ca-certificates \
        cmake \
        curl \
        git \
        ninja-build \
        pkg-config \
        tar \
        unzip \
        zip \
    && rm -rf /var/lib/apt/lists/*

COPY cmake/docker/prepare-vcpkg.sh /usr/local/bin/prepare-vcpkg.sh

WORKDIR /src

COPY vcpkg.json ./

# The vcpkg commit is defined only as builtin-baseline in vcpkg.json. A new
# baseline also needs a new VCPKG_SHA512.
RUN chmod 0755 /usr/local/bin/prepare-vcpkg.sh \
    && vcpkg_commit="$(sed -n 's/.*"builtin-baseline": *"\([0-9a-f]*\)".*/\1/p' vcpkg.json)" \
    && test -n "${vcpkg_commit}" \
    && /usr/local/bin/prepare-vcpkg.sh "${vcpkg_commit}" "${VCPKG_SHA512}"

COPY cmake/triplets/x64-linux-static.cmake ./cmake/triplets/

# Manifest mode: the packages come from vcpkg.json. vcpkg reads a baseline from
# git history, which the source tarball lacks. The tree is already at that
# commit, so the image's copy of the manifest drops the field.
RUN sed -i '/"builtin-baseline"/d' vcpkg.json \
    && /opt/vcpkg/vcpkg install \
        --triplet x64-linux-static \
        --overlay-triplets=/src/cmake/triplets \
        --x-install-root=/src/vcpkg_installed \
    && rm -rf /opt/vcpkg/buildtrees /opt/vcpkg/packages

COPY . .


# Runs the test suite with the compiler, libraries, and options of the shipped
# image: docker compose run --rm --build tests. The suite runs without root
# because file permission tests need that.
FROM dependencies AS test

RUN cmake --preset docker-linux-x64-test \
    && cmake --build --preset docker-linux-x64-test \
    && useradd --uid 10001 --no-create-home webv \
    && chown --recursive webv:webv out

USER webv
CMD ["ctest", "--preset", "docker-linux-x64-test"]


# The suite with ASan and UBSan: docker compose run --rm --build sanitizers.
FROM dependencies AS sanitizers

RUN cmake --preset docker-linux-x64-sanitizers \
    && cmake --build --preset docker-linux-x64-sanitizers \
    && useradd --uid 10001 --no-create-home webv \
    && chown --recursive webv:webv out

USER webv
CMD ["ctest", "--preset", "docker-linux-x64-sanitizers"]


# Formatting, linting, and static analysis: docker compose run --rm --build analysis.
FROM dependencies AS analysis

RUN apt-get update \
    && apt-get install --yes --no-install-recommends \
        clang-format \
        clang-tidy \
        cppcheck \
        shellcheck \
    && rm -rf /var/lib/apt/lists/*

CMD ["sh", "cmake/docker/run-analysis.sh"]


FROM dependencies AS build

# The pipes end in the grep that is the check itself.
# hadolint ignore=DL4006
RUN sed -i '/"builtin-baseline"/d' vcpkg.json \
    && cmake --preset docker-linux-x64-release \
    && cmake --build --preset docker-linux-x64-release \
    && cmake --install out/build/docker-linux-x64-release --prefix /opt/webv \
    && test -x /opt/webv/bin/webv \
    && find /opt/webv/lib -name 'libwebv_core.so' -print -quit | grep -q . \
    && ldd /opt/webv/bin/webv > /tmp/webv-ldd.txt \
    && ! grep -q 'not found' /tmp/webv-ldd.txt \
    && /opt/webv/bin/webv --version | grep -Eq '^webv [0-9]+\.[0-9]+\.[0-9]+$'


FROM ubuntu:${UBUNTU_VERSION} AS runtime

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install --yes --no-install-recommends \
        ca-certificates \
        curl \
        libstdc++6 \
        tini \
    && rm -rf /var/lib/apt/lists/* \
    && groupadd --gid 10001 webv \
    && useradd --uid 10001 --gid webv --home-dir /var/lib/webv \
        --shell /usr/sbin/nologin --no-create-home webv \
    && install --directory --owner webv --group webv /var/lib/webv

COPY --from=build --chown=webv:webv /opt/webv /opt/webv

ENV HOME=/var/lib/webv \
    XDG_DATA_HOME=/var/lib/webv \
    WEBV_OPENSERP_BASE_URL=http://host.docker.internal:7000

WORKDIR /opt/webv
USER 10001:10001

EXPOSE 7080
VOLUME ["/var/lib/webv"]

# The redirection and the exit code need a shell.
# hadolint ignore=DL3025
HEALTHCHECK --interval=30s --timeout=5s --start-period=20s --retries=3 \
    CMD curl --fail --silent --show-error http://127.0.0.1:7080/api/health > /dev/null || exit 1

STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/bin/tini", "--", "/opt/webv/bin/webv"]
CMD ["--bind", "0.0.0.0", "--port", "7080", "--no-browser"]
