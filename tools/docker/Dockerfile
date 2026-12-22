# Build box for the IPTV edition: zig + the webOS SDK sysroot (TV build), gcc + SDL2 + Mesa + Xvfb (desktop preview).
# The three downloads are separate stages, so BuildKit fetches them at the same time.
FROM debian:bookworm-slim AS fetch
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl xz-utils

FROM fetch AS zig
RUN mkdir /out && curl -fsSL https://ziglang.org/download/0.17.0/zig-x86_64-linux-0.17.0.tar.xz | tar xJ -C /out

FROM fetch AS sdk
RUN mkdir /out && curl -fsSL https://github.com/openlgtv/buildroot-nc4/releases/download/2026.11-webos/arm-webos-linux-gnueabi_sdk-buildroot-x86_64.tar.gz | tar xz -C /out

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates curl python3 file binutils make \
      gcc g++ libc6-dev libsdl2-dev libgl-dev libgl1-mesa-dri libcurl4-openssl-dev zlib1g-dev \
      xvfb xauth ffmpeg gdb procps nodejs npm \
 && npm install -g @webosose/ares-cli@2.4.0 && rm -rf /var/lib/apt/lists/*
COPY --from=zig /out /opt/origin
COPY --from=sdk /out /opt/origin/sdk
ENV ORIGIN_BUILD=/opt/origin ZIG=/opt/origin/zig-x86_64-linux-0.17.0/zig
WORKDIR /src
