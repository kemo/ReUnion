#!/bin/sh
# Runs the packet benchmark (tests/bench/bench_packets.cpp) in the Debian trixie i386 container: once
# natively for the time and the allocations per packet, once under callgrind for the instructions per
# packet. Writes .bench/callgrind.<scenario> files for callgrind_annotate.
# Usage: ./bench-linux.sh [scenarios]   (game queries flood bans connect; default: all)
set -e
cd "$(dirname "$0")"
IMAGE=${REUNION_DEV_IMAGE:-reunion-dev:trixie-386}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform linux/386 -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
mkdir -p .bench
docker run --rm --platform linux/386 -v "$PWD":/src -w /src "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  cmake -S tests -B /tmp/bench >/dev/null
  make -C /tmp/bench -j"$(nproc)" bench_packets 2>&1 | grep -E "error|Error" || true
  echo "== native (i386 on this host)"
  /tmp/bench/bench_packets $0
  echo "== callgrind: instructions (Ir) of the measured loop"
  rm -f .bench/callgrind.*
  valgrind --tool=callgrind --collect-atstart=no --callgrind-out-file=.bench/callgrind.out /tmp/bench/bench_packets $0 >/dev/null 2>&1
  for f in .bench/callgrind.out.*; do
    name=$(grep -m1 "^desc: Trigger: Client Request: " $f | sed "s/.*Request: //")
    ir=$(grep -m1 "^summary:" $f | cut -d" " -f2)
    mv "$f" ".bench/callgrind.$name"
    echo "$name Ir=$ir"
  done' "${*:-}"
