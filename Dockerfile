ARG UBUNTU_VERSION=24.04

FROM ubuntu:${UBUNTU_VERSION} AS build

ARG VCPKG_COMMIT=0611577cb91e188502a6757f402d7ff5a7ff3af8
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

RUN chmod 0755 /usr/local/bin/prepare-vcpkg.sh \
    && /usr/local/bin/prepare-vcpkg.sh "${VCPKG_COMMIT}" "${VCPKG_SHA512}"

WORKDIR /src

COPY cmake/triplets/x64-linux-static.cmake ./cmake/triplets/
COPY vcpkg.json ./

RUN /opt/vcpkg/vcpkg install --classic \
        --triplet x64-linux-static \
        --overlay-triplets=/src/cmake/triplets \
        --x-install-root=/src/vcpkg_installed \
        cpp-httplib \
        nlohmann-json \
        curl \
        utf8proc \
    && rm -rf /opt/vcpkg/downloads /opt/vcpkg/buildtrees \
        /opt/vcpkg/packages

COPY . .

RUN cmake --preset docker-linux-x64-release \
    && cmake --build --preset docker-linux-x64-release \
    && cmake --install out/build/docker-linux-x64-release --prefix /opt/webv \
    && test -x /opt/webv/bin/webv \
    && find /opt/webv/lib -name 'libwebv_core.so' -print -quit | grep -q . \
    && ldd /opt/webv/bin/webv > /tmp/webv-ldd.txt \
    && ! grep -q 'not found' /tmp/webv-ldd.txt \
    && /opt/webv/bin/webv | grep -Eq '^webv [0-9]+\.[0-9]+\.[0-9]+-dev$'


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

HEALTHCHECK --interval=30s --timeout=5s --start-period=20s --retries=3 \
    CMD curl --fail --silent --show-error http://127.0.0.1:7080/api/health > /dev/null || exit 1

STOPSIGNAL SIGTERM
ENTRYPOINT ["/usr/bin/tini", "--", "/opt/webv/bin/webv"]
CMD ["--bind", "0.0.0.0", "--port", "7080", "--no-browser"]
