# Pentarnion Studio methods paper

**Pentarnion Studio: symbolic and numerical computation with quaternions,
octonions, Clifford algebras and user-defined algebras**

Alireza Poshtkohi and Susanne Pumplün · In preparation

## Run a project

Use [Pentarnion Studio v1.0.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
Copy the project folder to a writable location, open its `.pprj` file in Studio,
select the script in the Project panel, and choose **Run File**. Projects with
multiple scripts describe the cases in their README.

| Project | Reproduces |
| --- | --- |
| [User-defined algebra](user-defined-algebra/) | Ordered products and left/right equation solves from a supplied multiplication table |
| [Quaternion rotation](quaternion-rotation/) | Quaternion rotation of a sampled trajectory and comparison with its direct real-coordinate transform |
| [Quaternion ODE](quaternion-ode/) | Trigonometric and elliptic cubic cases and a quaternion sine ODE, with analytic reference data |
| [Octonion ODE](octonion-ode/) | Opposite-signed responses to two bracketings, with an analytic reference and tolerance comparison |
| [Six-word Pentarnion ODEs](pentarnion-six-word-odes/) | Native and symbolic evaluations of six ordered cubic words and their Jacobians |
| [1D Clifford wave](1D-clifford-wave-pde/) | Linear and Kerr wave propagation, a characteristic reference, and convergence |
| [2D Clifford wave](2D-clifford-wave-pde/) | Standing and diagonal waves, with numerical errors and convergence |
| [1D Pentarnion PDE](1D-pentarnion-pde/) | Reaction–diffusion in one spatial dimension and the effect of quadratic bracketing |
| [2D Pentarnion PDE](2D-pentarnion-pde/) | Reaction–diffusion in two spatial dimensions, including component snapshots and spatial diagnostics |

Reference tables, plot styles, verification utilities, and saved figures and
CSV results are included where supplied. The scripts generate their own movie
files on builds with the required export support. The full 2D Clifford wave
run requires MP4 export support, which is available with a working Windows
H.264 encoder.

## Cite the software and code

Cite [Pentarnion Studio v1.0.0](https://doi.org/10.5281/zenodo.25111515) for the
software. For these projects, also record the Git commit you ran and any
changes to the numerical settings or dependencies.
