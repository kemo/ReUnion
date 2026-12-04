#!/bin/sh
# Builds reunion_mm_i386.so in a Debian trixie i386 container (the platform of the GAMERZ.ba CS 1.6 image)
# into .out/. The container image is tools/dev.Dockerfile, the same as for the tests.
# Usage: ./build-linux.sh   (needs Docker; REUNION_DEV_IMAGE overrides the image tag)
set -e
cd "$(dirname "$0")"
IMAGE=${REUNION_DEV_IMAGE:-reunion-dev:trixie-386}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform linux/386 -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
mkdir -p .out
docker run --rm --platform linux/386 -v "$PWD":/src -w /src "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  rm -rf /tmp/b && mkdir /tmp/b && cd /tmp/b && cmake /src >/dev/null && make -j"$(nproc)"
  cp /tmp/b/reunion/reunion_mm_i386.so /src/.out/
  # HLDS can load the old libstdc++ of its own folder: allow only the symbol versions of upstream releases
  for v in GLIBCXX_3.4.15 CXXABI_1.3.5; do
    max=$(objdump -T /src/.out/reunion_mm_i386.so | grep -oE "${v%_*}_[0-9.]+" | sort -uV | tail -1)
    if [ -n "$max" ] && [ "$(printf "%s\n%s\n" "$max" "$v" | sort -V | tail -1)" != "$v" ]; then
      echo "reunion_mm_i386.so needs $max, more than $v" >&2
      exit 1
    fi
  done'
ls -l .out/reunion_mm_i386.so
