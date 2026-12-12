#!/usr/bin/env bash
# Build the Studio sources with a private SDK. No system package changes.
set -euo pipefail

caller="$PWD"
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
cd "$root"
third="$root/third-party"
prefix="$third/linux"
build="$root/build/linux-release"
tool_dir="$third/build/linux-source-tools"
sdk="$third/build/linux-source-sdk"
lock="$third/linux-source-dependencies-linux-64.txt"
jobs="${PENTA_BUILD_JOBS:-4}"

usage() {
    printf 'Usage: bash tools/linux-source-build.sh [build|test|install <new-directory>]\n'
}

action="${1:-build}"
case "$action" in
    build|test) [[ "$#" -le 1 ]] || { usage >&2; exit 2; } ;;
    install) [[ "$#" -eq 2 ]] || { usage >&2; exit 2; } ;;
    --help|-h) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac
if [[ "$(uname -s)" != Linux || "$(uname -m)" != x86_64 ]]; then
    echo 'The included dependency environment is for x86-64 Linux.' >&2
    exit 1
fi
unset LD_LIBRARY_PATH LD_PRELOAD QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH
export PATH="$sdk/bin:$PATH"

download() {
    local url="$1" path="$2" hash="$3"
    if [[ ! -f "$path" ]]; then
        curl -fL --retry 3 "$url" -o "$path.part"
        mv -- "$path.part" "$path"
    fi
    printf '%s  %s\n' "$hash" "$path" | sha256sum --check -
}

prepare_sdk() {
    mkdir -p "$tool_dir" "$third/downloads"
    local release="$third/downloads/micromamba-linux-64-2.8.1.tar.bz2"
    download https://micro.mamba.pm/api/micromamba/linux-64/2.8.1 "$release" \
        8528263837623551a44464a372e5bd6b0b856479a83d2a77490a19dd98da3b06
    if [[ ! -x "$tool_dir/bin/micromamba" ]]; then
        tar -xjf "$release" -C "$tool_dir" bin/micromamba
    fi
    export MAMBA_ROOT_PREFIX="$tool_dir/mamba"
    local key
    key=$(sha256sum "$lock" | cut -d ' ' -f 1)
    if [[ ! -f "$sdk/.penta-dependency-lock" || $(<"$sdk/.penta-dependency-lock") != "$key" ]]; then
        if [[ -d "$sdk/conda-meta" ]]; then
            echo "An SDK already exists at $sdk. Move it aside to install the dependency lock." >&2
            exit 1
        fi
        "$tool_dir/bin/micromamba" create --yes --no-rc --prefix "$sdk" --file "$lock"
        printf '%s\n' "$key" > "$sdk/.penta-dependency-lock"
    fi
}

prepare_eigen() {
    local archive="$third/downloads/eigen-3.4.0.tar.gz"
    local source="$third/sources/eigen-3.4.0"
    download https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz "$archive" \
        8586084f71f9bde545ee7fa6d00288b264a2b7ac3607b974e54d13e7162c1c72
    if [[ ! -d "$source" ]]; then
        mkdir -p "$third/sources"
        tar -xzf "$archive" -C "$third/sources"
    fi
    cmake -S "$source" -B "$third/build/eigen" -G Ninja \
        -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_TESTING=OFF -DEIGEN_BUILD_DOC=OFF
    cmake --install "$third/build/eigen"
}

prepare_openblas() {
    if [[ -d "$prefix/openblas-openmp" ]]; then
        bash tools/bootstrap-linux-openblas.sh
        return
    fi
    local system_blas=/usr/lib64/openblas-openmp/libopenblas.so.0
    if [[ -f "$system_blas" ]] && printf '%s  %s\n' \
        d915a7be5938176d30352c12ae1b3eceff10b693b88c50141a3d0b2231f03ee5 "$system_blas" |
        sha256sum --check --status; then
        # Reuse the GNU OpenMP RPM build already verified on openSUSE.
        local import="$tool_dir/openblas"
        local notices="$import/share/licenses/openblas"
        local upstream=https://raw.githubusercontent.com/OpenMathLib/OpenBLAS/v0.3.29
        mkdir -p "$import/include" "$import/lib" "$notices"
        cp "$sdk/include/"{cblas.h,openblas_config.h,lapack.h,lapacke.h,lapacke_config.h,lapacke_mangling.h,lapacke_utils.h} \
            "$import/include/"
        cp -L "$system_blas" "$import/lib/"
        download "$upstream/LICENSE" "$third/downloads/OpenBLAS-0.3.29-LICENSE" \
            190b5a9c8d9723fe958ad33916bd7346d96fab3c5ea90832bb02d854f620fcff
        download "$upstream/lapack-netlib/LICENSE" "$third/downloads/OpenBLAS-0.3.29-LAPACK-LICENSE" \
            978539245c405775bf347b1256c36df4daf8b69a64b099e94b1d53742201621e
        cp "$third/downloads/OpenBLAS-0.3.29-LICENSE" "$notices/OPENBLAS-LICENSE.txt"
        cp "$third/downloads/OpenBLAS-0.3.29-LAPACK-LICENSE" "$notices/LAPACK-LICENSE.txt"
        printf '%s\n' 'openSUSE libopenblas_openmp0-0.3.29-7.2.x86_64' > "$notices/PROVENANCE.txt"
        bash tools/bootstrap-linux-openblas.sh --from-sdk "$import"
    else
        local compiler="$tool_dir/compilers"
        mkdir -p "$compiler"
        ln -sfn "$sdk/bin/x86_64-conda-linux-gnu-gfortran" "$compiler/gfortran"
        PATH="$compiler:$PATH" LIBRARY_PATH="$sdk/lib" bash tools/bootstrap-linux-openblas.sh
    fi
}

run_tests() (
    if [[ -n "${DISPLAY:-}" ]]; then
        ctest --preset linux-release --parallel "$jobs"
        return
    fi
    if command -v xvfb-run >/dev/null; then
        xvfb-run -a ctest --preset linux-release --parallel "$jobs"
        return
    fi
    if ! command -v Xvfb >/dev/null; then
        echo 'Run the tests from a desktop session or install Xvfb.' >&2
        return 1
    fi
    local screen_file server
    screen_file=$(mktemp)
    Xvfb -displayfd 3 -screen 0 1600x1000x24 -nolisten tcp 3>"$screen_file" &
    server=$!
    trap 'kill "$server" 2>/dev/null || true; rm -f -- "$screen_file"' EXIT
    for ((attempt=0;attempt<50;++attempt)); do
        [[ ! -s "$screen_file" ]] || break
        kill -0 "$server" 2>/dev/null || return 1
        sleep 0.2
    done
    [[ -s "$screen_file" ]] || { echo 'Xvfb failed to provide a display.' >&2; return 1; }
    DISPLAY=":$(<"$screen_file")" ctest --preset linux-release --parallel "$jobs"
)

case "$action" in
    build)
        for tool in gcc g++ cmake ninja make curl unzip tar sha256sum readelf; do
            command -v "$tool" >/dev/null || { echo "Install $tool before building Studio." >&2; exit 1; }
        done
        prepare_sdk
        export CMAKE_PREFIX_PATH="$sdk"
        export PKG_CONFIG_PATH="$sdk/lib/pkgconfig:$sdk/share/pkgconfig"
        export CMAKE_POLICY_VERSION_MINIMUM=3.5
        export PENTA_BUILD_JOBS="$jobs" JOBS="$jobs"
        prepare_eigen
        prepare_openblas
        for dependency in sundials xlsxio fitting evolution mfem mathtext; do
            bash "tools/bootstrap-linux-$dependency.sh"
        done
        cmake --preset linux-release \
            -DCMAKE_CXX_COMPILER="$(command -v g++)" \
            -DCMAKE_PREFIX_PATH="$prefix;$sdk" -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG" \
            -DQt6_DIR="$sdk/lib/cmake/Qt6" -DVTK_DIR="$sdk/lib/cmake/vtk-9.6" \
            -DPENTA_BUILD_IDE=ON -DPENTA_BUILD_TESTS=ON -DPENTA_BUILD_WORKSHEETS=ON \
            -DPENTA_BUILD_SYMBOLIC_WORKFLOW=ON -DPENTA_BUILD_PETSC=OFF \
            -DPENTA_FLINT_ROOT="$sdk" -DPENTA_MPFR_ROOT="$sdk" -DPENTA_MPC_ROOT="$sdk"
        cmake --build --preset linux-release --parallel "$jobs"
        ;;
    test)
        run_tests
        ;;
    install)
        destination="$2"
        [[ "$destination" = /* ]] || destination="$caller/$destination"
        cmake --build --preset linux-release --target penta-package-linux --parallel "$jobs"
        "$build/bin/penta-package-linux" --build-dir "$build" --sdk-prefix "$sdk" \
            --qt-plugin-dir "$sdk/lib/qt6/plugins" --output "$destination"
        ;;
esac
