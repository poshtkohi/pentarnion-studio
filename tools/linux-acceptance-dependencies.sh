#!/usr/bin/env bash
# Run inside a disposable Linux CI/QA environment. Project dependencies install
# under third-party; system package installation is an explicit caller action.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
export PENTA_BUILD_JOBS="${PENTA_BUILD_JOBS:-2}"
export JOBS="$PENTA_BUILD_JOBS"
bash tools/bootstrap-linux-openblas.sh
bash tools/bootstrap-linux-sundials.sh
bash tools/bootstrap-linux-xlsxio.sh
bash tools/bootstrap-linux-fitting.sh
bash tools/bootstrap-linux-evolution.sh
bash tools/bootstrap-linux-mfem.sh
bash tools/bootstrap-linux-mathtext.sh
bash tools/bootstrap-linux-vtk.sh
printf 'All project-local Linux dependencies built successfully.\n'
