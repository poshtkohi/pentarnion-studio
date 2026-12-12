#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."

version=0.3.29
archive="third-party/downloads/OpenBLAS-$version.tar.gz"
prefix="third-party/linux/openblas-openmp"
case "$#" in
  0) ;;
  2) [[ "$1" == --from-sdk ]] || { echo "Usage: $0 [--from-sdk <prefix>]" >&2; exit 2; } ;;
  *) echo "Usage: $0 [--from-sdk <prefix>]" >&2; exit 2 ;;
esac
if [[ -e "$prefix" ]]; then
  if [[ "$#" == 0 && -f "$prefix/lib/libopenblas.so.0" &&
      -f "$prefix/include/cblas.h" && -f "$prefix/include/lapacke.h" ]]; then
    echo "Reusing the local OpenMP OpenBLAS SDK at $prefix."
    exit 0
  fi
  echo "OpenBLAS SDK directory already exists at $prefix. Move it aside before replacing it." >&2
  exit 1
fi

mkdir -p third-party/linux third-party/build
stage=$(mktemp -d "$PWD/third-party/build/openblas-openmp.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
sdk="$stage/install"
if [[ "$#" == 2 ]]; then
  # An offline SDK bundles one GNU OpenMP LP64 DSO, its headers and notices.
  input=$(realpath -e "$2")
  mkdir -p "$sdk/lib" "$sdk/share"
  cp -L "$input/lib/libopenblas.so.0" "$sdk/lib/"
  cp -RL "$input/include" "$sdk/include"
  cp -RL "$input/share/licenses" "$sdk/share/licenses"
else
  command -v gcc >/dev/null && command -v gfortran >/dev/null ||
    { echo 'Install GCC and GNU Fortran before building the OpenMP OpenBLAS SDK.' >&2; exit 1; }
  mkdir -p "$(dirname -- "$archive")"
  if [[ ! -f "$archive" ]]; then
    curl -fL --retry 3 "https://codeload.github.com/OpenMathLib/OpenBLAS/tar.gz/refs/tags/v$version" \
      -o "$stage/OpenBLAS.tar.gz"
    mv -- "$stage/OpenBLAS.tar.gz" "$archive"
  fi
  printf '%s  %s\n' 38240eee1b29e2bde47ebb5d61160207dc68668a54cac62c076bb5032013b1eb "$archive" |
    sha256sum --check -
  tar -xzf "$archive" -C "$stage"
  source_dir="$stage/OpenBLAS-$version"
  flags=(CC=gcc FC=gfortran USE_OPENMP=1 NUM_THREADS=64 NO_STATIC=1)
  case "$(uname -m)" in
    x86_64|aarch64) flags+=(DYNAMIC_ARCH=1) ;;
  esac
  make -C "$source_dir" -j "${PENTA_BUILD_JOBS:-4}" "${flags[@]}" shared
  install_prefix="$PWD/$prefix"
  make -C "$source_dir" "${flags[@]}" "PREFIX=$install_prefix" "DESTDIR=$stage" install
  sdk="$stage$install_prefix"
  notices="$sdk/share/licenses/openblas"
  mkdir -p "$notices"
  cp "$source_dir/LICENSE" "$notices/OPENBLAS-LICENSE.txt"
  cp "$source_dir/lapack-netlib/LICENSE" "$notices/LAPACK-LICENSE.txt"
fi

test -f "$sdk/include/cblas.h"
test -f "$sdk/include/lapacke.h"
test -f "$sdk/lib/libopenblas.so.0"
readelf -d "$sdk/lib/libopenblas.so.0" | grep -F '(SONAME)' | grep -F '[libopenblas.so.0]' >/dev/null
readelf -d "$sdk/lib/libopenblas.so.0" | grep -F '(NEEDED)' | grep -F '[libgomp.so.1]' >/dev/null
mv -T -- "$sdk" "$prefix"
echo "Staged GNU OpenMP OpenBLAS at $prefix."
