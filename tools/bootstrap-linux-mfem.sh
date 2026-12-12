#!/usr/bin/env bash
set -euo pipefail
project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
dependency_root="$project_root/third-party"
source_dir="$dependency_root/mfem-source-4.10"
build_dir="$dependency_root/mfem-build-linux"
prefix="$dependency_root/linux"
archive="$dependency_root/mfem-4.10-d964264.zip"
commit=d964264cdb9a13e94a201b6c236c7721e0c8765f
expected=cbc7a7c813b4aeaeab50d5825812c88322d8df234b473b1b982fb8b8de7f4625
jobs="${JOBS:-2}"
[[ "$jobs" =~ ^[0-9]+$ ]] && (( jobs>=1 && jobs<=64 )) || { echo 'JOBS must be1..64' >&2; exit 1; }
mkdir -p "$dependency_root"
if [[ ! -f "$archive" ]]; then curl --fail --location --output "$archive" "https://codeload.github.com/mfem/mfem/zip/$commit"; fi
printf '%s  %s\n' "$expected" "$archive" | sha256sum --check --status || { echo 'MFEM archive SHA256 mismatch' >&2; exit 1; }
cmake "-DMFEM_ARCHIVE=$archive" "-DMFEM_SOURCE=$source_dir" \
  "-DMFEM_COMMIT=$commit" "-DMFEM_EXPECTED_HASH=$expected" -P "$project_root/tools/stage-mfem.cmake"
cmake -S "$source_dir" -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
  -DMFEM_PRECISION=double -DMFEM_USE_MPI=OFF -DMFEM_USE_METIS=OFF -DMFEM_USE_LAPACK=OFF \
  -DMFEM_USE_EXCEPTIONS=ON -DMFEM_THREAD_SAFE=ON -DMFEM_USE_MEMALLOC=OFF \
  -DMFEM_USE_OPENMP=OFF -DMFEM_USE_LEGACY_OPENMP=OFF -DMFEM_ENABLE_TESTING=OFF \
  -DMFEM_ENABLE_EXAMPLES=OFF -DMFEM_ENABLE_MINIAPPS=OFF
cmake --build "$build_dir" --target install --parallel "$jobs"
mkdir -p "$prefix/share/licenses/mfem"
cp "$source_dir/LICENSE" "$source_dir/NOTICE" "$prefix/share/licenses/mfem/"
