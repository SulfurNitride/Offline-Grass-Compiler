FROM docker.io/highcanfly/llvm4msvc:latest

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        git \
        ninja-build \
        pkg-config \
        python3 \
        tar \
        unzip \
        zip \
    && rm -rf /var/lib/apt/lists/*

RUN ln -s Version.Lib /usr/share/msvc/sdk/lib/um/x86_64/Version.lib

ARG VCPKG_COMMIT=ec62869cdd9f80413abb5e4c1d8b68688df932f4
RUN git clone https://github.com/microsoft/vcpkg.git /opt/vcpkg \
    && git -C /opt/vcpkg checkout "${VCPKG_COMMIT}" \
    && /opt/vcpkg/bootstrap-vcpkg.sh -disableMetrics

ENV VCPKG_ROOT=/opt/vcpkg
ENV VCPKG_DISABLE_METRICS=1
ENV VCPKG_DEFAULT_BINARY_CACHE=/vcpkg-cache
ENV VCPKG_DOWNLOADS=/root/.cache/vcpkg/downloads
ENV CL=""
ENV LINK=""

WORKDIR /work
ENTRYPOINT ["/work/scripts/build.sh"]
