 {"PENTA-interpolation","Interpolation and Approximation","Toolboxes · Interpolation and Approximation",QStringLiteral(R"HELP(
Interpolate a sampled function between observations, reconstruct fields on grids or estimate values at scattered points. Studio uses real coordinate axes and supports real, complex, Pentarnion and generic algebra-valued observations.

| Topic | What it covers |
| --- | --- |
| [One-Dimensional Interpolation](penta-help://topic/PENTA-interpolation-one-dimensional) | Linear, nearest, cubic, periodic spline, PCHIP, Akima and modified Akima. |
| [Regular Grid Interpolation](penta-help://topic/PENTA-interpolation-grids) | Paired queries on the 2D and 3D grids, and point queries in general dimensions. |
| [Scattered Data Interpolation and Approximation](penta-help://topic/PENTA-interpolation-scattered) | Nearest, Delaunay linear interpolation, inverse-distance weighting and Gaussian radial-basis fitting. |
| [Algebra-Valued Interpolation](penta-help://topic/PENTA-interpolation-algebra) | Coordinatewise interpolation without extracting coefficients manually. |

## A first calculation

```p
matrix x=[0,1,2,3];
matrix y=[0,1,8,27];
display(interp1(x,y,1.5));          % 4.5, using linear interpolation
display(interp1(x,y,1.5,"spline")); % 3.375, reproducing x^3
```

The default three-argument interp1 call retains piecewise linear interpolation. A real query gives a single sample, while a matrix of queries gives a corresponding matrix of samples.

In the current toolbox approximation includes inverse-distance and smoothed radial-basis fitting on scattered observations. For fitting a parameterised model, see [curvefit](penta-help://topic/PENTA-command-curvefit), [lsqfit](penta-help://topic/PENTA-command-lsqfit) and [Optimisation](penta-help://topic/PENTA-optimisation). To evaluate an integrator's stored dense solution between its output times, use [deval](penta-help://topic/PENTA-command-deval).

Open the [interpolation examples](examples/interpolation/one-dimensional/spline-and-periodic.p) or the complete [Interpolation and Approximation guide](docs/interpolation.md).
)HELP")},
 {"PENTA-interpolation-one-dimensional","One-Dimensional Interpolation","Toolboxes · Interpolation and Approximation · Curves",QStringLiteral(R"HELP(
Use [interp1](penta-help://topic/PENTA-command-interp1) when a function is sampled along a strictly monotone real coordinate (increasing or decreasing) such as time. Supply real coordinate knots and one field value per knot.

```p
matrix x=[0,1,2,3];
matrix values=[0,1,8,27];
matrix queries=[0.5,1.5,2.5];
matrix reconstruction=interp1(x,values,queries,"spline");
assert(norm(reconstruction-[0.125,3.375,15.625],"fro")<1e-12);
```

## Choose an interpolant

| Method string | Behaviour |
| --- | --- |
| linear (default) | Connect consecutive samples with straight segments. |
| nearest | Select the nearest knot value. |
| spline or cubic | Not-a-knot cubic spline, including endpoints. |
| natural or natural_spline | Cubic spline with zero second derivative at the two outer knots. |
| periodic or periodic_cubic | Cyclic cubic spline with matching endpoint values and derivatives. |
| pchip | Monotone shape-preserving cubic Hermite interpolation. |
| akima or makima | Akima or modified Akima local cubic Hermite interpolation. |

For monotone scalar samples, PCHIP is designed to preserve monotonicity between knots. Akima methods use local slope information and can be useful on irregular smooth data. A cubic spline has continuous first and second derivatives at interior knots and can overshoot the observed range.

## Boundary policy

The optional fifth argument selects error (default for nonperiodic methods), clamp or extrap. Clamp evaluates at the nearest boundary coordinate, and extrap extends the endpoint piece of the interpolant outside the knot interval. Choose extrapolation only when that mathematical continuation makes sense for the data.

Periodic cubic interpolation requires a repeated endpoint sample and uses periodic wrapping for queries outside the sampled cycle by default.

```p
matrix t=[0,1,2,3,4];
matrix periodic_values=[0,1,0,-1,0];
real a=interp1(t,periodic_values,0.5,"periodic");
real b=interp1(t,periodic_values,4.5,"periodic");
assert(abs(a-b)<1e-12);
```

Use finite samples and distinct, strictly monotone knots. Periodic cubic needs at least four knots including the repeated endpoint, with matching first and last values in every stored coefficient. Nonperiodic interpolants allow one or two knots, yielding constant or linear interpolation where applicable. A three-point not-a-knot spline is a quadratic.

Open [Spline and periodic interpolation](examples/interpolation/one-dimensional/spline-and-periodic.p) and [Shape-preserving interpolation](examples/interpolation/one-dimensional/shape-preserving.p).
)HELP")},
 {"PENTA-interpolation-grids","Regular Grid Interpolation","Toolboxes · Interpolation and Approximation · Gridded Fields",QStringLiteral(R"HELP(
Use [interp2](penta-help://topic/PENTA-command-interp2), [interp3](penta-help://topic/PENTA-command-interp3) or [interpnd](penta-help://topic/PENTA-command-interpnd) when samples lie on the Cartesian product of strictly monotone coordinate axes. Each axis can be increasing or decreasing, and grid spacing can be nonuniform.

## Two-dimensional fields

Store the value at x(c), y(r) in row r, column c. interp2 accepts paired coordinates of the same shape or broadcasts a scalar query coordinate over the shape of the other query.

```p
matrix x=[0,1,2];
matrix y=[0,2];
matrix f=[0,2,4;6,8,10]; % f(x,y)=2*x+3*y
matrix values=interp2(x,y,f,[0.5,1.5],[1,0]);
assert(norm(values-[4,3],"fro")<1e-12);
```

## Three dimensions and higher

Flatten samples in grid-axis order, first axis fastest. For interp3, a flat vector or a matrix with Nx columns and Ny*Nz rows can hold the samples. In that matrix, rows traverse y before the next z plane.

interpnd accepts two to sixteen axes as a tuple, a flat sample vector and a real query matrix. Each row of the query matrix describes one point, with one column per axis. The result is one column of field values. interp3 and interpnd can also take typed sample tensors with dimensions in axis order.

```p
matrix a=[0,1];
matrix v=[0,1,2,3,4,5,6,7];
matrix q=[0.2,0.3,0.4;1,1,1];
matrix f=interpnd((a,a,a),v,q);
assert(norm(f-[2.4;7],"fro")<1e-12);
```

Multilinear interpolation is the default. Nearest chooses the nearest grid samples. The cubic methods use separable interpolation along coordinate axes in order. For shape-preserving nonlinear methods, the result can depend on the axis order. Use enough samples in each direction for the selected method, and repeat the endpoint along every periodically interpolated grid axis when using periodic interpolation.

The boundary policy is the same as for interp1. Queries are paired points. Construct query coordinates with meshgrid if a Cartesian grid of evaluation points is desired.

Open [Rectangular and volume grids](examples/interpolation/regular-grids/rectangular-and-volume.p) and [Multidimensional interpolation](examples/interpolation/regular-grids/multidimensional.p).
)HELP")},
 {"PENTA-interpolation-scattered","Scattered Data Interpolation and Approximation","Toolboxes · Interpolation and Approximation · Scattered Fields",QStringLiteral(R"HELP(
Use [scatteredinterp](penta-help://topic/PENTA-command-scatteredinterp) when sample sites are irregular. Nearest, IDW and RBF support one to sixteen coordinate dimensions. Supply an N by D real coordinate matrix, one sample per row, and a Q by D real query matrix. Results are a Q by 1 column.

| Method string | Behaviour |
| --- | --- |
| nearest (default) | Nearest observed site using Euclidean distances. |
| linear | Piecewise-affine interpolation on Delaunay triangles in 2D or tetrahedra in 3D. |
| idw | Inverse-distance weighting with positive power (default 2). |
| rbf | Gaussian radial-basis interpolation or smoothing. |

## Affine interpolation

```p
matrix sites=[0,0;1,0;0,1];
matrix samples=[1;3;4];
matrix results=scatteredinterp(sites,samples,[0.25,0.5],"linear");
assert(abs(results(1)-3)<1e-12);
```

Piecewise-affine interpolation needs distinct sites spanning the chosen dimension. It supports up to 4096 sites. Its default exterior policy is error when a query lies outside the convex hull. Use "nearest" as the optional boundary argument to select the nearest observed value for an exterior query.

## Distance-based approximation

Nearest, inverse-distance weighting and radial basis fitting are defined at exterior queries as well as interior queries. Omit the boundary argument for these three methods. Their output outside the observed region should still be assessed against the data.

```p
matrix sites=[0,0;2,0;0,2;2,2];
matrix samples=[0;2;4;6];
matrix y=scatteredinterp(sites,samples,[1,1],"idw",options(power=2));
matrix smooth=scatteredinterp(sites,samples,sites,"rbf",options(shape=1,smoothing=0.1));
```

A positive inverse-distance power gives closer sites more influence. Exact site queries return the observed value. The Gaussian RBF shape is a positive radius relative to the largest site-coordinate span. RBF fitting supports up to 512 sites and checks the numerical conditioning of its fitting system. Zero smoothing requests interpolation at the observed sites. Positive smoothing regularizes the fitting system and may change the fitted values at those sites. Sites and observations must be finite. Scale physical coordinate axes appropriately when their units or characteristic ranges differ, since distances depend on the chosen coordinates.

Open [Piecewise-linear scattered data](examples/interpolation/scattered-data/scattered-linear.p) or [Scattered approximation](examples/interpolation/scattered-data/scattered-approximation.p).
)HELP")},
 {"PENTA-interpolation-algebra","Algebra-Valued Interpolation","Toolboxes · Interpolation and Approximation · Algebra Samples",QStringLiteral(R"HELP(
The interpolation routines can take Pentarnion and generic finite-dimensional algebra values as observations. Studio uses their ordered real basis coordinates internally, with one shared interpolation location per algebra-valued sample, and reconstructs the same value type.

```p
pentarnionmatrix samples=[i,j];
pentarnion p=interp1([0,1],samples,0.25);
assert(norm2(p-(0.75*i+0.25*j))<1e-24);

algebra L=builtin_algebra("lie_so3");
element<L> q=interp1([0,1],[L.x,L.y],0.5);
assert(algebra_norm(q-(0.5*L.x+0.5*L.y))<1e-12);
```

Interpolation only needs the real vector-space structure of the algebra. This includes nonunital and nonassociative algebras as well as multiplication tables supplied with import_algebra. Every stored sample must use a compatible algebra and its declared basis.

For linear, spline, nearest and other methods that are linear in the sample coordinates (for fixed knots and queries), the same real interpolation weights act on all basis coordinates. PCHIP and Akima compute slopes from each coordinate separately, so their nonlinear shape selection can depend on the chosen basis. Monotonicity of an individual coordinate does not imply monotonicity, constant norm, a group constraint or geometric invariants of the entire algebra element. To interpolate rotations or constrained states on a manifold, supply the appropriate geometric interpolation algorithm.

Open [Algebra-valued interpolation](examples/interpolation/algebra-valued/algebra-samples.p), which also demonstrates a regular grid in the nonunital Lie algebra and an imported dual-number algebra.
)HELP")},
