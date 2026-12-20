#!/usr/bin/env sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
configuration=${1:-Release}
action=${2:-Build}
case "$configuration" in Debug) preset=linux-debug;; Release) preset=linux-release;; Headless) preset=linux-headless;; *) echo 'Expected Debug, Release or Headless' >&2; exit 2;; esac
cd "$root"
cmake --preset "$preset"
if [ "$action" = Clean ] || [ "$action" = Rebuild ]; then
  cmake --build --preset "$preset" --target clean
  [ "$action" != Clean ] || exit 0
fi
cmake --build --preset "$preset" --parallel "${PENTA_BUILD_JOBS:-4}"
if [ "$action" = Check ]; then ctest --preset "$preset"; fi
