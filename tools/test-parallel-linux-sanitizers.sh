#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf 'Usage: %s [all|asan-ubsan|tsan] [source-directory]\n' "$0"
}
mode=${1:-all}
if [[ $# -gt 2 ]]; then usage >&2; exit 2; fi
case "$mode" in
  all|asan-ubsan|tsan) ;;
  -h|--help) usage; exit 0 ;;
  *) usage >&2; exit 2 ;;
esac
if [[ $(uname -s) != Linux ]]; then
  printf 'These checks require native Linux execution or a Linux guest.\n' >&2
  exit 2
fi

script_directory=$(cd -- "$(dirname -- "$0")" && pwd -P)
source_root=$(cd -- "${2:-$script_directory/..}" && pwd -P)
compiler=${CXX:-c++}
repetitions=${PENTA_SANITIZER_REPETITIONS:-3}
if [[ ! "$repetitions" =~ ^([1-9]|1[0-9]|20)$ ]]; then
  printf 'PENTA_SANITIZER_REPETITIONS must be an integer from 1 to 20.\n' >&2
  exit 2
fi
build_directory=$(mktemp -d)
trap 'rm -rf -- "$build_directory"' EXIT
printf 'Linux runtime: '; uname -srmo
"$compiler" --version | sed -n '1p'
printf 'Worker settings: 1 and 4, %s repetitions each\n' "$repetitions"

check() {
  local configuration=$1 flags test workers round
  case "$configuration" in
    asan-ubsan) flags=(-fsanitize=address,undefined) ;;
    tsan) flags=(-fsanitize=thread) ;;
  esac
  for test in task_scheduler task_synchronization; do
    local sources=("$source_root/src/runtime/task_scheduler.cpp")
    if [[ "$test" == task_scheduler ]]; then
      sources+=("$source_root/src/runtime/thread_budget.cpp" "$source_root/tests/runtime/task_scheduler_tests.cpp")
    else
      sources+=("$source_root/src/runtime/task_synchronization.cpp" "$source_root/tests/task_synchronization_tests.cpp")
    fi
    "$compiler" -std=c++20 -O1 -g -pthread -Wall -Wextra -Wpedantic -Werror \
      -fno-omit-frame-pointer -fno-optimize-sibling-calls -fno-pie -no-pie \
      "${flags[@]}" -I "$source_root/src" "${sources[@]}" -o "$build_directory/$test"
    for workers in 1 4; do
      for ((round=1; round<=repetitions; ++round)); do
        printf '%s %s workers=%s repetition=%s\n' "$configuration" "$test" "$workers" "$round"
        PENTA_TASK_WORKERS="$workers" \
        ASAN_OPTIONS="${ASAN_OPTIONS:-halt_on_error=1:detect_leaks=1:detect_stack_use_after_return=1}" \
        UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:print_stacktrace=1}" \
        TSAN_OPTIONS="${TSAN_OPTIONS:-halt_on_error=1}" \
          timeout 60s "$build_directory/$test"
      done
    done
  done
}

if [[ "$mode" == all || "$mode" == asan-ubsan ]]; then check asan-ubsan; fi
if [[ "$mode" == all || "$mode" == tsan ]]; then check tsan; fi

