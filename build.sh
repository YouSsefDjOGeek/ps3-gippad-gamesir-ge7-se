# SPDX-License-Identifier: GPL-2.0-only
#!/usr/bin/env bash
# Build gippad.sprx inside the toolchain container (image ps3dev-build, toolchain in
# the Docker volume ps3dev). Run from Git Bash on Windows or any shell with Docker.
#   ./build.sh            build
#   ./build.sh clean      remove build output
# Output: build/gippad.sprx (plus .prx and .elf for inspection).
set -euo pipefail
cd "$(dirname "$0")"
# Git Bash rewrites /src into C:/Program Files/Git/src unless told not to.
export MSYS_NO_PATHCONV=1
# The sandboxed shell cannot start Docker Desktop's credential helper; this config
# copy has none (contexts are copied so the desktop-linux endpoint still resolves).
CFG="${DOCKER_CONFIG:-$HOME/.docker}"
if [ -n "${GIPPAD_DOCKER_CONFIG:-}" ]; then CFG="$GIPPAD_DOCKER_CONFIG"; fi
docker run --rm \
  -v ps3dev:/usr/local/ps3dev \
  -v "$(pwd -W 2>/dev/null || pwd):/src" \
  -e PS3DEV=/usr/local/ps3dev -e PSL1GHT=/usr/local/ps3dev \
  -e PATH=/usr/local/ps3dev/bin:/usr/local/ps3dev/ppu/bin:/usr/bin:/bin \
  -w /src ps3dev-build \
  bash -c 'make "$@" 2>&1 && mkdir -p build && cp -f gippad.sprx gippad.prx gippad.prx.elf build/ 2>/dev/null || true; ls -la build/*.sprx 2>/dev/null' -- "$@"
