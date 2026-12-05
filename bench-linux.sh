#!/bin/sh
# Runs the packet benchmark (tests/bench/bench_packets.cpp) in the Debian trixie i386 container: once
# natively for the time and the allocations per unit, once under callgrind for the instructions of the
# plugin per unit (inclusive Ir of its hooks, without the cost of the fake engine and the loop).
# Writes .bench/callgrind.<scenario> files for callgrind_annotate.
# Usage: ./bench-linux.sh [scenarios]   (game queries flood bans connect; default: all)
# BENCH_BANS (default 5000) and BENCH_PACKETS (default 20000) set the size of the bans scenario.
set -e
cd "$(dirname "$0")"
IMAGE=${REUNION_DEV_IMAGE:-reunion-dev:trixie-386}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
	docker build --platform linux/386 -t "$IMAGE" -f tools/dev.Dockerfile tools
fi
mkdir -p .bench
docker run --rm --platform linux/386 -e BENCH_BANS -e BENCH_PACKETS -v "$PWD":/src -w /src "$IMAGE" sh -c '
  set -e
  git config --global --add safe.directory /src
  cmake -S tests -B /tmp/bench >/dev/null
  make -C /tmp/bench -j"$(nproc)" bench_packets 2>&1 | grep -E "error|Error" || true
  echo "== native (i386 in the container; the time is emulated on a non-x86 host)"
  /tmp/bench/bench_packets $0 | tee /tmp/native.txt
  echo "== callgrind: instructions of the plugin hooks per unit"
  rm -f .bench/callgrind.*
  valgrind --tool=callgrind --instr-atstart=no --callgrind-out-file=.bench/callgrind.out /tmp/bench/bench_packets $0 >/dev/null 2>&1
  for f in .bench/callgrind.out.*; do
    name=$(grep -m1 "^desc: Trigger: Client Request: " $f | sed "s/.*Request: //")
    mv "$f" ".bench/callgrind.$name"
    units=$(awk -v n="$name" "\$1 == n { print \$2 }" /tmp/native.txt)
    callgrind_annotate --inclusive=yes --threshold=100 ".bench/callgrind.$name" 2>/dev/null \
      | grep -E ":(Reunion_PreprocessPacket|SV_Frame_hook|SV_ConnectClient_hook|Steam_NotifyClientDisconnect_hook)\(" \
      | awk -v n="$name" -v u="$units" "{ gsub(\",\", \"\", \$1); ir += \$1 } END { printf \"%-8s %9.1f Ir/unit\\n\", n, ir / u }"
  done
  rm -f .bench/callgrind.out' "${*:-}"
