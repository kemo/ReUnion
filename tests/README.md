# Tests and benchmark for the ban list change

A fake ReHLDS engine (`fake_engine.cpp`) loads the real plugin sources and calls their hooks: the packet
hook, the frame hook, the connect hooks and the console commands. The tests, the benchmark and the fuzz
target use it. Each script needs Docker and builds `tools/dev.Dockerfile` (Debian trixie) first.

- `./test-linux.sh [filter]`: the limiter, flood and ban tests on i386, with ASan + UBSan and with -O3.
- `./bench-linux.sh [scenarios]`: the packet benchmark on i386, natively and under callgrind. The callgrind
  number is the instructions of the plugin hooks per packet (`Ir/unit`). `BENCH_BANS` and `BENCH_PACKETS`
  set the size of the `bans` scenario.
- `./fuzz-linux.sh [seconds]`: libFuzzer on `fuzz_query` (packets, frames and ban commands from 8 addresses), on
  i386 without the leak check, in processes of 3 000 inputs (ASan runs out of 32-bit address space after
  about 5 000 inputs under QEMU). On master it stops at once on a known over-read: the `equal()` macro of
  `server_info.cpp` compares `sizeof s - 1` bytes, also when the packet is shorter (a separate fix).

The ASan build skips the UBSan shift check: on master UBSan stops at `rand() << 16` in `server_info.cpp`
(a signed shift overflow at start), which this change does not touch.
