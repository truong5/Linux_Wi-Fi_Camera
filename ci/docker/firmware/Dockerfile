FROM debian:13

ENV DEBIAN_FRONTEND=noninteractive
ENV HOME=/root

# System dependencies required by SLT and Simplicity Commander
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    curl \
    unzip \
    bzip2 \
    file \
    git \
    python3 \
    libgl1 \
    libdbus-1-3 \
    libglib2.0-0 \
    && rm -rf /var/lib/apt/lists/*

# Install Silicon Labs SLT CLI
RUN set -eux; \
    mkdir -p /opt/silabs/slt; \
    curl -fsSL \
      https://www.silabs.com/documents/public/software/slt-cli-1.1.4-linux-x64.zip \
      -o /tmp/slt.zip; \
    unzip -q /tmp/slt.zip -d /opt/silabs/slt; \
    SLT_BIN="$(find /opt/silabs/slt -type f -name slt -perm /111 -print -quit)"; \
    test -n "$SLT_BIN"; \
    ln -s "$SLT_BIN" /usr/local/bin/slt; \
    rm /tmp/slt.zip; \
    slt --version

# Install pinned Silicon Labs packages and toolchains
WORKDIR /opt/silabs-env

COPY pkg.slt pkg.lock ./

RUN set -eux; \
    slt --non-interactive install \
        --check-updates=false \
        -f pkg.slt; \
    test -f autogen/pkg.slconf; \
    cp autogen/pkg.slconf /opt/silabs-env/pkg.slconf; \
    printf 'include = [\n  "/opt/silabs-env/pkg.slconf"\n]\n' \
        > /opt/silabs-env/user.slconf

# Mark this image as having preinstalled dependencies
ENV SILABS_PREINSTALLED=1
ENV SILABS_SLCONF=/opt/silabs-env/user.slconf

WORKDIR /workspace

CMD ["/bin/bash"]
