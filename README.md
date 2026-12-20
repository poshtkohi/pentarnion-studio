# Pentarnion Studio 1.1

**A unified open-source environment for scientific computing with symbolic mathematics, native numerical solvers, 3D geometry, meshing and multiphysics modelling.**

Studio treats quaternions, pentarnions, octonions, Clifford algebras and user-defined algebras as first-class objects. You can also calculate with real and complex numbers in the same language. Studio preserves the order and grouping of products from symbolic expressions to numerical models.

[Download for Windows x64](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-1.1.0-Windows-x64.exe) · [Source ZIP](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-1.1.0-Source.zip) · [Checksums](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/SHA256SUMS.txt) · [Release notes](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0) · [Website](https://pentarnion.com)

[![Studio 1.1 showing a pentarnion reaction–diffusion script, two coefficient surfaces and their heat maps](docs/images/pentarnion-studio-1.1.png)](docs/images/pentarnion-studio-1.1.png)

[Run the pictured simulation](docs/demos/pentarnion_coefficient_fields.p) · The solver advances all five pentarnion coefficients on a 64 × 64 grid. The surfaces and heat maps show the final *i* and *j* components.

## Start with a model

Open an example’s `.pprj` file, select a script and choose **Run File**. For Model Builder projects, choose **Modelling → Open from Editor** to explore the geometry, mesh, equations and results together. Save a model as a `.pmp` file or send its generated script back to the editor.

### Geometry and Meshing

[![Tetrahedral mesh of a conducting plate with a square opening in the Model Builder Mesh view](docs/images/studio-1.1-mesh.png)](docs/images/studio-1.1-mesh.png)

**[A conducting plate with a square opening](examples/multiphysics/model-builder/builder-window/)** · Cut a window in a solid using Open CASCADE, then generate a tetrahedral mesh with Gmsh. Increase the opening from 1 m to 1.5 m. With a fixed voltage across the thickness, the expected current falls from 20 A to 18 A.

### Multiphysics Modelling

[![Calculated temperature in kelvin around the cooled bore of a perforated plate in Model Builder](docs/images/studio-1.1-temperature.png)](docs/images/studio-1.1-temperature.png)

**[Cooling a perforated plate](examples/multiphysics/model-builder/builder-perforated-plate/)** · Inspect the steady temperature field and change the bore radius. Compare the heat leaving the boundaries with the heat generated in the plate. For a coupled study, try [Joule heating](examples/multiphysics/model-builder/builder-joule-heating/), which uses electrical losses as the heat source.

The [multiphysics examples](examples/multiphysics/) cover 138 projects in 15 groups, including stationary and transient studies, surface–volume coupling, solid mechanics and fluid flow. Try [quaternion diffusion](examples/multiphysics/algebra-valued-fields/adaptive-quaternion-diffusion/) to follow all four components of an algebra-valued field.

## Studio 1.1 guides

| Read online | What you can try | Offline copy |
| --- | --- | --- |
| [Quick Start](https://github.com/poshtkohi/pentarnion-studio/blob/v1.1.0/docs/guides/Pentarnion-Studio-Quick-Start.pdf) | Run a calculation and inspect a first solution. | [Download PDF](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-Quick-Start.pdf) |
| [Programming Fundamentals](https://github.com/poshtkohi/pentarnion-studio/blob/v1.1.0/docs/guides/Pentarnion-Studio-Programming-Fundamentals.pdf) | Write scripts, work with algebras and solve differential equations. | [Download PDF](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-Programming-Fundamentals.pdf) |
| [Geometry and Meshing](https://github.com/poshtkohi/pentarnion-studio/blob/v1.1.0/docs/guides/Pentarnion-Studio-Geometry-and-Meshing.pdf) | Construct a solid and check the quality of a mesh. | [Download PDF](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-Geometry-and-Meshing.pdf) |
| [Multiphysics Modelling](https://github.com/poshtkohi/pentarnion-studio/blob/v1.1.0/docs/guides/Pentarnion-Studio-Multiphysics-Modelling.pdf) | Set up a coupled model, run a study and verify the result. | [Download PDF](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-Multiphysics-Modelling.pdf) |

## Explore the workspace

- **Native algebra and solvers** · [Evaluate a function on algebra elements](examples/special-functions/algebra-valued/), differentiate symbolic expressions or run a differential equation with a native callback.
- **Scientific toolboxes** · Explore [special functions](docs/special-functions.md), [interpolation and approximation](docs/interpolation.md), [statistics](docs/statistics.md) and [signal processing](docs/signal-processing.md).
- **Model Builder** · Follow the [geometry and meshing](docs/geometry-and-meshing.md) and [multiphysics](docs/multiphysics-modelling.md) examples from a sketch to a solved field.
- **Pentarnion Copilot** · Ask about selected code, investigate diagnostics or request a check for a model. Configure a provider and review the context you share. Verify generated code and scientific results independently.
- **Exports** · Export supported scripts to MATLAB or Python and read the generated compatibility report. The Windows installer includes neither Python nor its wheels. Install the dependencies listed in the export in your own Python environment. Machine Learning and Lean use separate, optional downloads.

[Browse all examples](examples/) · [Language specifications](specs/) · [Build on Windows or Linux](docs/BUILDING.md) · [Tested platforms](docs/TESTED_PLATFORMS.md) · [Contribute](CONTRIBUTING.md) · [Report a security issue](SECURITY.md)

## What is included

The repository contains the editor and GUI, parser/type checker/interpreter,
native callback generators, algebra implementations, numerical module interfaces
and implementations, export runtimes, regression tests, synthetic examples,
dependency locks and build recipes. The optional standalone Windows packaging
sources, native bridge and compiled export adapters are in `packaging/`.

Native ODE and other supported numerical callbacks compile to cached DLL/SO
modules. Changing runtime parameter values does not require recompiling an
unchanged callback. Matrix and solver operations share Studio's CPU budget.
Nonassociative multiplication retains operand order and parentheses.

Supported native algebra contexts include real and complex numbers, Pentarnions,
quaternions, octonions, sedenions, dual numbers and dual quaternions, and validated
user-supplied multiplication tables. Consult the specifications for the exact
operations implemented in each context.

## Build entry points

After preparing the dependencies described in the build guide:

```powershell
# Windows; one build worker by default
powershell -ExecutionPolicy Bypass -File tools/build-windows.ps1 -Help
```

```sh
# Linux; one build worker by default
bash tools/build-linux.sh --help
```

These scripts configure and build with CMake/Ninja. They do not silently download
or install system packages. The documented bootstrap step prepares dependencies
separately. The same CMake graph is used by the Code::Blocks project.

## Citation

Cite [Pentarnion Studio 1.1.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0) by Alireza Poshtkohi and Susanne Pumplün, together with the exact revision and settings you used. The [citation file](CITATION.cff) lists the authors and related work. The [Zenodo record for 1.0.0](https://doi.org/10.5281/zenodo.25111515) identifies the earlier release.

The [Studio methods paper](https://arxiv.org/abs/2612.23481) describes native algebra and symbolic and numerical computation. The [reproduction projects](publications/studio/) accompany that paper. The geometry, meshing and multiphysics tools presented here came later.

## Research papers

Research by Alireza Poshtkohi and Susanne Pumplün provides the mathematical
background and describes the software.

1. [A Five-Dimensional Nonassociative Algebra: elliptic integrability and bracketing-dependent dynamics](https://arxiv.org/abs/2610.34202).
2. [From Quaternions to Pentarnions I: Algebra, geometry, and a spin model](https://arxiv.org/abs/2610.31485).
3. [From Quaternions to Pentarnions II: quadratic differential equations](https://arxiv.org/abs/2610.34201).
4. [Pentarnion Studio: symbolic and numerical computation with quaternions, octonions, Clifford algebras and user-defined algebras](https://arxiv.org/abs/2612.23481).

See [paper details and citation formats](docs/RESEARCH_PAPERS.md). Cite the relevant
papers when using their scientific results, alongside the exact software version.
The preprints are separate research works; their manuscripts are not distributed
under the software licence merely by being cited here.

## Installation and verification

The Windows x64 installer is unsigned. Download [SHA256SUMS.txt](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/SHA256SUMS.txt) and compare the installer digest before running it.

```powershell
Get-FileHash -Algorithm SHA256 .\Pentarnion-Studio-1.1.0-Windows-x64.exe
```

For source builds, follow the [build guide](docs/BUILDING.md) and [CAD prerequisites](docs/cad-build.md). See the [Windows component notices](packaging/LICENSE-NOTICES.txt), [CAD sources and notices](https://github.com/poshtkohi/pentarnion-studio/releases/download/v1.1.0/Pentarnion-Studio-1.1.0-CAD-Sources.zip) and [redistribution notes](docs/REDISTRIBUTION.md).

## Licence

Pentarnion Studio's first-party code, documentation, examples and reusable
runtime helpers are licensed under the [Apache License 2.0](LICENSE).
See [NOTICE](NOTICE) for attribution and retained
[GTG Cell Studio](https://www.gtgcell.com) component provenance.

Third-party code, libraries, fonts and tools retain their own licences and
notices; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and
[redistribution guidance](docs/REDISTRIBUTION.md). Users' independently authored
models, scripts, data and results do not automatically acquire Studio's licence.

Copyright © 2026 Alireza Poshtkohi and Susanne Pumplün.
