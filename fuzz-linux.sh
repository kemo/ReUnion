#!/bin/sh
# Builds the libFuzzer targets (clang, ASan, UBSan) and runs them in parallel in a Debian trixie container of
# the native platform of the Docker host. Work files go to .fuzz/: corpus/, crashes/, <target>.log.
# Usage: ./fuzz-linux.sh [seconds per target, default 600] [targets, default all]
# Replay a crash on i386: ./test-linux.sh builds replay_<target>; see tests/fuzz/replay_main.cpp.
set -e
cd "$(dirname "$0")"
SECONDS_PER_TARGET=${1:-600}
[ $# -gt 0 ] && shift
TARGETS=${*:-fuzz_connect fuzz_query fuzz_config}
ARCH=$(docker version -f '{{.Server.Arch}}')
IMAGE=${REUNION_FUZZ_IMAGE:-reunion-dev:trixie-$ARCH}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform "linux/$ARCH" -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
mkdir -p .fuzz
docker run --rm --platform "linux/$ARCH" -v "$PWD":/src -w /src \
  -e ASAN_OPTIONS=detect_leaks=1 -e UBSAN_OPTIONS=print_stacktrace=1 "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  CXX=clang++ cmake -S tests -B /tmp/fuzz -DFUZZ=ON >/dev/null
  make -C /tmp/fuzz -j"$(nproc)" $1 2>&1 | grep -E "error|Error" || true
  cmake -S tests -B /tmp/seeds >/dev/null
  make -C /tmp/seeds -j"$(nproc)" fuzz_seeds 2>&1 | grep -E "error|Error" || true
  rm -rf .fuzz/seeds && /tmp/seeds/fuzz_seeds .fuzz/seeds
  for t in $1; do
    mkdir -p .fuzz/corpus/$t .fuzz/crashes/$t
    /tmp/fuzz/$t .fuzz/corpus/$t .fuzz/seeds/$t -dict=.fuzz/seeds/$t.dict -max_len=4096 -timeout=10 \
      -max_total_time=$0 -print_final_stats=1 -artifact_prefix=.fuzz/crashes/$t/ > .fuzz/$t.log 2>&1 &
  done
  wait
  for t in $1; do
    echo "== $t: $(grep -c . .fuzz/$t.log) log lines, $(ls .fuzz/crashes/$t | wc -l) crash files"
    grep -E "^stat::(number_of_executed_units|average_exec_per_sec|peak_rss_mb)|^#[0-9]+.*DONE|ERROR|SUMMARY" .fuzz/$t.log | tail -6
  done' "$SECONDS_PER_TARGET" "$TARGETS"
