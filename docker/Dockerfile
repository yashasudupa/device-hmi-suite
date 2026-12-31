FROM ubuntu:24.04 AS fw-base

ENV DEBIAN_FRONTEND=noninteractive
WORKDIR /workspace

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    git \
    python3 \
    python3-pip \
    gcc-arm-none-eabi \
    binutils-arm-none-eabi \
    libnewlib-arm-none-eabi \
    ca-certificates \
  && rm -rf /var/lib/apt/lists/*

CMD ["bash"]

FROM fw-base AS host-qt

RUN apt-get update && apt-get install -y --no-install-recommends \
    libgtest-dev \
    qt6-base-dev \
    qml6-module-qtquick \
  && rm -rf /var/lib/apt/lists/*