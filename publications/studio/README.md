# Pentarnion Studio methods paper

**Pentarnion Studio: symbolic and numerical computation with quaternions,
octonions, Clifford algebras and user-defined algebras**

Alireza Poshtkohi and Susanne Pumplün · In preparation

## Run a project

For the numerical examples, use [Pentarnion Studio v1.0.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
Copy the project folder to a writable location, open its `.pprj` file in Studio,
select the script in the Project panel, and choose **Run File**. The
[quaternion ODE guide](quaternion-ode/README.md) explains the build requirement
for the direct symbolic checks.

| Project | In the short paper |
| --- | --- |
| [User-defined algebra](user-defined-algebra/) | Ordered products and left/right equation solves from a supplied multiplication table |
| [Quaternion rotation](quaternion-rotation/) | Quaternion rotation of a sampled trajectory and comparison with its direct real-coordinate transform |
| [Quaternion ODE](quaternion-ode/) | A trigonometric quaternion cubic with an exact reference and symbolic residual check |
| [Octonion ODE](octonion-ode/) | Opposite-signed responses to two bracketings, with an analytic reference and tolerance comparison |
| [1D Clifford wave](1D-clifford-wave-pde/) | Linear and Kerr wave propagation, a characteristic reference, and convergence |
| [2D Clifford wave](2D-clifford-wave-pde/) | Standing and diagonal waves, with numerical errors and convergence |

The quaternion ODE project also contains two supplementary benchmarks, an
[elliptic cubic](quaternion-ode/README.md#elliptic-cubic) and a
[quaternion sine ODE](quaternion-ode/README.md#quaternion-sine-ode). Their
specifications, independent references, and figures are documented with the project.

The two Clifford wave projects include exported MP4s. To regenerate the movies,
use a build with MP4 export support, such as Windows with a working H.264 encoder.

## Cite the software and code

Cite [Pentarnion Studio v1.0.0](https://doi.org/10.5281/zenodo.25111515) for the
software. For these projects, also record the Git commit you ran and any
changes to the numerical settings or dependencies.
