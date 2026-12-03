#!/bin/sh
# Builds and runs the unit tests in a Debian trixie i386 container, the platform of the GAMERZ.ba server.
# Two builds: with ASan and UBSan, and with the -O3 code generation flags of the plugin.
# Usage: ./test-linux.sh [test name filter]   (needs Docker; REUNION_DEV_IMAGE overrides the image tag)
set -e
cd "$(dirname "$0")"
IMAGE=${REUNION_DEV_IMAGE:-reunion-dev:trixie-386}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform linux/386 -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
docker run --rm --platform linux/386 -e REUNION_TEST_DUMP \
  -e ASAN_OPTIONS=halt_on_error=0:detect_leaks=0 -e ASAN_SYMBOLIZER_PATH=/usr/bin/llvm-symbolizer -e UBSAN_OPTIONS=print_stacktrace=1 \
  -v "$PWD":/src -w /src "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  for variant in asan release; do
    flags=""; [ $variant = asan ] && flags="-DSANITIZE=ON"
    cmake -S tests -B /tmp/b-$variant $flags >/dev/null
    make -C /tmp/b-$variant -j"$(nproc)" reunion_tests 2>&1 | grep -E "error|warning: unused|Error" || true
    echo "== $variant"
    /tmp/b-$variant/reunion_tests "$0"
  done' "${1:-}"
