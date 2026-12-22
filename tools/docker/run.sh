#!/bin/bash
# Runs a command in the build box (tools/docker/Dockerfile), the repo at /src and the build folder on a Docker volume:
#   docker build -t origin-iptv-build - < tools/docker/Dockerfile
#   tools/docker/run.sh tools/build.sh webos
#   tools/docker/run.sh tools/package.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && { pwd -W 2>/dev/null || pwd; })"   # (Git Bash on Windows: the C:/ form Docker wants)
MSYS_NO_PATHCONV=1 exec docker run --rm -i ${DOCKER_ARGS:-} -v "$ROOT:/src" -v origin-iptv-objs:/src/build -w /src origin-iptv-build "$@"
