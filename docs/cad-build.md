# Building Geometry and Meshing

Pentarnion Studio uses **Open CASCADE Technology** for boundary representation, geometric measurements, solid modelling and Boolean operations. The native `penta-cad` worker owns the kernel. A separate [Gmsh](https://gmsh.info/) executable meshes BREP geometry and handles STEP and IGES conversion. The language checker and Help work independently of these programs.

## Windows x64

Start from a working Windows source build with the Studio UCRT64 dependencies, compiler and Ninja. Run these commands from the source root in PowerShell. The commands below assume the normal tools are on PATH. The project-local CMake and CTest executables also live in `third-party/windows-deps/ucrt64/bin`.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/bootstrap-cad-windows.ps1
cmake --preset windows-release -DPENTA_BUILD_CAD=ON
cmake --build --preset windows-release --parallel 4 --target pentarnion-studio penta-run penta-check penta_cad_shapes_tests penta_cad_mesh_tests penta_cad_language_tests
ctest --test-dir build/windows-release --output-on-failure -R '^(cad_|cli_run_cad_)'
```

The bootstrap script checks [the CAD dependency lock](../third-party/cad.lock.json). It pins the UCRT64 OpenCASCADE 7.9.3-1 package and Gmsh 5.0.0 for Windows. It uses `curl.exe` and a `tar.exe` with Zstandard support. The archives go into `third-party/downloads` and the extracted files into `third-party/occt-sdk` and `third-party/gmsh`. For an offline build, supply the two archives with the filenames in the lock and add `-Offline` to the first command. The script verifies existing installations and stops on a mismatch.

On Windows, the MSYS2 UCRT64 7.9.3-2 and 7.9.3-3 packages crashed during solid classification in tests with enclosed spheres. CMake rejects those two package revisions when their package metadata is present. If you already have one, close Studio and move `third-party/occt-sdk` to a backup location before running the bootstrap again. Keep the original SDK until the nested-domain tests pass.

CMake stages the selected OCCT DLLs and required UCRT64 runtime libraries alongside `bin/penta-cad.exe`. It copies the Gmsh executable and accompanying documentation to `bin/tools/gmsh` and OCCT notices to `bin/licenses/opencascade`. For the MinGW build it also copies the available oneTBB, libgcc, libstdc++ and winpthreads notices from each selected runtime prefix to `bin/licenses/cad-runtime`. Keep the build tree together. Each CAD run uses a temporary working directory and a restricted executable search path. No global SDK installation is needed.

The CAD tests run all 18 example scripts in the build tree. The six finite element projects need the usual Studio solver modules and native compiler. To try the desktop interface, open [the drilled solid project](../examples/geometry-and-meshing/solid-operations/project.pprj) and choose **Run File**.

In **Help → About Pentarnion Studio**, check **Libraries** for the components and **Native Modules** for the paths and availability of `opencascade` and `gmsh`. **Licences** reads the local OpenCASCADE licence and exception, Gmsh licence, credits and component notices when you open the tab.

## Check the desktop gallery

The desktop regression runs the profile, plate and partition projects in one figure manager. To export all 18 example plots with the same renderer, use a new directory for the PNGs. Running this command again replaces the matching images in that directory.

```powershell
cmake --build --preset windows-release --parallel 4 --target penta_raster_presentation_tests
$env:PENTA_CAD_GALLERY_OUTPUT = Join-Path $PWD "build/windows-release/cad-gallery"
try {
    ctest --test-dir build/windows-release --output-on-failure -R '^raster_presentation_gui$'
} finally {
    Remove-Item Env:PENTA_CAD_GALLERY_OUTPUT
}
```

## Other build configurations

Set `PENTA_BUILD_CAD=OFF` to omit the modelling worker. CMake chooses the initial default by detecting OCCT headers and the Gmsh program. Set the option explicitly if adding the dependencies to a previously configured build. Enabling the toolbox requires the development libraries as well as the headers.

On Linux, provide an OpenCASCADE development installation with `include/opencascade` and the required TK libraries, plus an executable Gmsh with OpenCASCADE support. The runtime locates the worker beside the running executable via `/proc/self/exe`. CMake records the full Gmsh path. The following is an example configuration for a prepared Linux development environment. The validation described here was performed on Windows.

```sh
cmake --preset linux-release -DPENTA_BUILD_CAD=ON \
  -DPENTA_OCCT_ROOT=/usr -DPENTA_GMSH_EXECUTABLE=/usr/bin/gmsh
cmake --build --preset linux-release --parallel 4 --target pentarnion-studio penta-run penta_cad_shapes_tests penta_cad_mesh_tests penta_cad_language_tests
ctest --test-dir build/linux-release --output-on-failure -R '^(cad_|cli_run_cad_)'
```

## Diagnose a failed run

- If a worker is missing, check the selected build directory and rebuild the runner or desktop target. Running a different Studio executable can select a different set of tools.
- If the worker starts but meshing fails, first try `cadmesh(cadbox(0,0,0,1,1,1),0.25)`. Check the dimensions, units and size of the original request before reducing the element size.
- For a surface exchange, verify the imported solid count and volume before requesting tetrahedra. The [user guide](geometry-and-meshing.md) explains sewing, refinement and mesh quality.

The [language specification](../specs/geometry_and_meshing_v0_2.txt) defines the records and execution limits. This setup covers local builds. It makes no changes to release packages.
