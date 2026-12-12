#!/usr/bin/env bash
set -euo pipefail
project_root="${1:-$(cd "$(dirname "$0")/.." && pwd)}"
third="$project_root/third-party"
archive="$third/downloads/pagmo2-v2.19.1.tar.gz"
source="$third/sources/pagmo2-2.19.1"
prefix="$third/pagmo-sdk"
mkdir -p "$third/downloads" "$third/sources"
if [[ ! -f "$archive" ]]; then
  curl -fL --retry 3 https://github.com/esa/pagmo2/archive/refs/tags/v2.19.1.tar.gz -o "$archive"
fi
printf '%s  %s\n' ecc180e669fa6bbece959429ac7d92439e89e1fd1c523aa72b11b6c82e414a1d "$archive" | sha256sum --check -
if [[ ! -f "$source/CMakeLists.txt" ]]; then tar -xzf "$archive" -C "$third/sources"; fi
cmake "-DPENTA_PAGMO_SOURCE_DIR=$source" -P "$project_root/tools/patch-pagmo-state.cmake"
# Eigen, TBB and Boost.Serialization must already be available; this script
# installs no system packages and keeps all generated files in third-party.
cmake -S "$source" -B "$third/build/pagmo2" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$third/linux" \
  -DPAGMO_WITH_EIGEN3=ON -DPAGMO_BUILD_STATIC_LIBRARY=ON \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DPAGMO_BUILD_TESTS=OFF
cmake --build "$third/build/pagmo2" --parallel "${PENTA_BUILD_JOBS:-4}"
cmake --install "$third/build/pagmo2"
mkdir -p "$prefix/share/licenses/pagmo2"
cp "$source/COPYING.gpl3" "$source/COPYING.lgpl3" "$prefix/share/licenses/pagmo2/"
