# Debian trixie with the build, test, fuzz and profile tools of ReUnion.
# The test and benchmark scripts build it for linux/386 (the platform of the game server); the fuzz script
# builds it for the native platform of the host.
FROM debian:trixie-slim
RUN apt-get -qq update \
 && apt-get -qq install -y --no-install-recommends \
      build-essential cmake git ca-certificates python3 \
      clang llvm libclang-rt-dev valgrind \
 && rm -rf /var/lib/apt/lists/*
