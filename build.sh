#!/bin/bash
# Builds version.dll with MinGW-w64. "build.sh debug" adds the local test server.
set -e
cd "$(dirname "$0")"
[ "$1" = debug ] && set -- DEBUG=1
exec make -s -j"$(nproc)" "$@"
