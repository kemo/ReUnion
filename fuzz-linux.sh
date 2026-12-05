#!/bin/sh
# Builds the libFuzzer targets (clang, ASan, UBSan) and runs them in a Debian trixie i386 container: master does
# not compile on 64-bit platforms. Work files go to .fuzz/: corpus/, crashes/, <target>.log.
# No leak check: LeakSanitizer hangs under QEMU, which runs i386 on a non-x86 host.
# Usage: ./fuzz-linux.sh [seconds per target, default 600] [targets, default all]
# Replay a crash on i386: ./test-linux.sh builds replay_<target>; see tests/fuzz/replay_main.cpp.
set -e
cd "$(dirname "$0")"
SECONDS_PER_TARGET=${1:-600}
[ $# -gt 0 ] && shift
TARGETS=${*:-fuzz_query}
IMAGE=${REUNION_DEV_IMAGE:-reunion-dev:trixie-386}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform linux/386 -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
mkdir -p .fuzz
docker run --rm --platform linux/386 -v "$PWD":/src -w /src \
  -e ASAN_OPTIONS=detect_leaks=0 -e UBSAN_OPTIONS=print_stacktrace=1 "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  CXX=clang++ cmake -S tests -B /tmp/fuzz -DFUZZ=ON >/dev/null
  make -C /tmp/fuzz -j"$(nproc)" $1 2>&1 | grep -E "error|Error" || true
  cmake -S tests -B /tmp/seeds >/dev/null
  make -C /tmp/seeds -j"$(nproc)" fuzz_seeds 2>&1 | grep -E "error|Error" || true
  rm -rf .fuzz/seeds && /tmp/seeds/fuzz_seeds .fuzz/seeds
  # Under QEMU the 32-bit ASan allocator runs out of address space after about 5 000 inputs in one process
  # (master too): run 3 000 inputs per process and keep the corpus.
  for t in $1; do
    mkdir -p .fuzz/corpus/$t .fuzz/crashes/$t
    : > .fuzz/$t.log
    end=$(( $(date +%s) + $0 ))
    while [ $(date +%s) -lt $end ] && [ -z "$(ls .fuzz/crashes/$t)" ]; do
      /tmp/fuzz/$t .fuzz/corpus/$t .fuzz/seeds/$t -dict=.fuzz/seeds/$t.dict -max_len=4096 -timeout=30 \
        -runs=3000 -print_final_stats=1 -artifact_prefix=.fuzz/crashes/$t/ >> .fuzz/$t.log 2>&1 || true
    done
  done
  for t in $1; do
    echo "== $t: $(grep -c . .fuzz/$t.log) log lines, $(ls .fuzz/crashes/$t | wc -l) crash files"
    echo "   $(grep "^stat::number_of_executed_units" .fuzz/$t.log | awk "{ n += \$2 } END { print n }") inputs in $(grep -c "^stat::number_of_executed_units" .fuzz/$t.log) processes, $(ls .fuzz/corpus/$t | wc -l) in the corpus"
    grep -E "ERROR|SUMMARY|CHECK failed" .fuzz/$t.log | tail -4
  done' "$SECONDS_PER_TARGET" "$TARGETS"
