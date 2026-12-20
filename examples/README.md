# Pentarnion Studio examples

Start with a short calculation, or browse by topic to find an example close to your own problem.

## Run an example

1. Download or clone the repository and keep each project folder together so its data and styles are available.
2. In [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0), choose **Open Project** and select the example’s `.pprj` file. You can also open a standalone `.p` script or `.pw` worksheet directly.
3. Open the script and choose **Run File**. Check the project README, when supplied, for inputs, expected results and any extra requirements.

## Start here

| Example | What to try |
| --- | --- |
| [Pentarnion calculations](core-programming/calculations/) | Run `main.p` and inspect a pentarnion, its square and its inverse in the Command Window. |
| [Arrays, masks and grids](core-programming/array-shapes/) | Run `main.p` to reshape matrices, select elements with a mask and build coordinate grids. |
| [Object-oriented programming](core-programming/object-oriented-programming/) | Start with `value-classes.p`, then explore virtual methods or operator overloading. |
| [Pentarnion ODE quick start](ordinary-differential-equations/ode-decay/) | Run `main.p` to solve a decay equation with `odesolve` and inspect the sampled solution. |
| [Heat-equation check](pdes-and-finite-elements/pde-patterns/) | Run `heat_equation_check.p` to compare a numerical solution with an analytic reference. |
| [Figures and mathematical labels](visualization/figure-layout/) | Run `main.p` to create and arrange 2D and 3D plots with mathematical labels. |

## New in Studio 1.1

| Toolbox | First experiment |
| --- | --- |
| [Geometry and Meshing](geometry-and-meshing/) | [Build and mesh a branched cell](geometry-and-meshing/branched-cell/) |
| [Multiphysics Modelling](multiphysics/) | [Change the voltage in an electrothermal strip](multiphysics/model-builder/builder-joule-heating/) |
| [Special Functions](special-functions/) | [Compare functions across algebra bases](special-functions/algebra-valued/) |
| [Interpolation and Approximation](interpolation/) | [Interpolate sampled data](interpolation/one-dimensional/) |
| [Statistics](statistics/) | [Fit a model and inspect the estimates](statistics/fitting-and-inference/) |
| [Signal Processing](signal-processing/) | [Examine a frequency spectrum](signal-processing/fourier-and-spectra/) |

## Browse by topic

### Programming and execution

| Category | Examples include |
| --- | --- |
| [Core Programming](core-programming/) | Data structures, classes, exceptions, files, string processing and serialization |
| [Studio Native Extensions](native-extension/) | A C++ extension that evaluates ordered Pentarnion dynamics |
| [Parallel Computing](parallel-computing/) | Parallel loops, background jobs, parameter searches and native ensembles |
| [Research Tools and Studio](research-tools-and-studio/) | Experiment bundles, research archives, editor tools and portable code exports |

### Algebra and symbolic mathematics

| Category | Examples include |
| --- | --- |
| [Algebra and Identities](algebra-and-identities/) | Multiplication tables, ordered products, associators and exact identities |
| [Symbolic Polynomials and Ideals](symbolic-polynomials-and-ideals/) | Factorization, polynomial systems, ideals and algebraic feasibility |
| [Symbolic Calculus and Series](symbolic-calculus-and-series/) | Symbolic derivatives, series and coordinate expressions |
| [Linear Algebra and Tensors](linear-algebra-and-tensors/) | Matrix decompositions, sparse operators and tensor calculations |
| [Precision Arithmetic](precision-arithmetic/) | Computations with exact and multiprecision numbers |

### Differential equations and dynamics

| Category | Examples include |
| --- | --- |
| [Ordinary Differential Equations](ordinary-differential-equations/) | Solver methods, native callbacks, Jacobians and verification |
| [Differential-Algebraic Equations](differential-algebraic-equations/) | Constrained systems, consistent initialization and event handling |
| [Delay and Fractional Equations](delay-and-fractional-equations/) | Time delays, history functions and fractional dynamics |
| [Partial Differential Equations and Finite Elements](pdes-and-finite-elements/) | Diffusion, conservation laws, meshes and finite-element refinement |
| [Stochastic Equations](stochastic-equations/) | Stochastic integration and sample-path comparisons |
| [Dynamics and Bifurcations](dynamics-and-bifurcations/) | Discrete maps, continuation, periodic orbits and chaos |
| [Validated Dynamics](validated-dynamics/) | Numerical bounds and certificates for dynamical systems |
| [Geometry and Physical Models](geometry-and-physical-models/) | Coordinates, differential forms, mechanics and physical units |

### Data, optimization and figures

| Category | Examples include |
| --- | --- |
| [Statistics and Signal Processing](statistics-and-signal-processing/) | Descriptive statistics, spectral analysis and uncertainty |
| [Inference and Experiment Design](inference-and-experiment-design/) | Parameter fitting, sensitivity, Bayesian inference and identifiability |
| [Optimization and Control](optimization-and-control/) | Root finding, objective optimization and state-space analysis |
| [Graphs and Networks](graphs-and-networks/) | Graph paths, Laplacians and network dynamics |
| [Machine Learning](machine-learning/) | Trainable models, differentiable algebra and expression ranking |
| [Visualization](visualization/) | Figure layout, publication plots, interactive controls and field animations |

## Paper examples

- [Published studies](published-studies/) includes examples on bracketing-dependent dynamics, spin geometry and Pentarnion gravity.
- [Studio methods paper](../publications/studio/) provides the reproduction projects, reference data, figures and movies for the [Studio methods preprint](https://arxiv.org/abs/2612.23481).

For individual project filenames, see the [plain-text project inventory](README.txt).
