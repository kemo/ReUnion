#!/bin/sh
# Builds reunion_mm_i386.so in a Debian trixie container (the base of the GAMERZ.ba CS 1.6 image) into .out/.
# Usage: ./build-linux.sh   (needs Docker; on an ARM host the amd64 image runs under emulation)
set -e
cd "$(dirname "$0")"
mkdir -p .out
docker run --rm --platform linux/amd64 -v "$PWD":/src -w /src debian:trixie-slim sh -c '
  apt-get -qq update >/dev/null
  apt-get -qq install -y --no-install-recommends gcc-multilib g++-multilib cmake make git ca-certificates >/dev/null
  git config --global --add safe.directory /src
  rm -rf /tmp/b && mkdir /tmp/b && cd /tmp/b && cmake /src >/dev/null && make -j"$(nproc)"
  cp /tmp/b/reunion/reunion_mm_i386.so /src/.out/'
ls -l .out/reunion_mm_i386.so
