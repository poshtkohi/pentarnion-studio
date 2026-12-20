# Interpolation and Approximation

Use **Help → Toolboxes → Interpolation and Approximation** in Studio to explore interpolation by sampling geometry. Copilot retrieves the same local references and command descriptions.

## Command reference

| Command | Arguments | Return |
| --- | --- | --- |
| `interp1(x,v,xq[,method[,boundary]])` | Strictly monotone real axis (increasing or decreasing) and one observation per knot. | Scalar or matrix with the query shape. |
| `interp2(x,y,v,xq,yq[,method[,boundary]])` | Two real grid axes, Ny×Nx samples (or a flat vector or typed tensor), and paired query coordinates. | Scalar or matrix with the paired query shape. |
| `interp3(x,y,z,v,xq,yq,zq[,method[,boundary]])` | Three real grid axes, a flat sample vector, (Ny×Nz)×Nx sample matrix, or typed tensor. | Scalar or matrix with the paired query shape. |
| `interpnd((x,y,...),v,Q[,method[,boundary]])` | Tuple of real axes, flattened samples or typed tensor, Q×D query matrix (one point per row). | Q×1 field values. |
| `scatteredinterp(P,v,Q[,method[,boundary]][,options(...)])` | N×D scattered site matrix, N samples and Q×D query matrix. | Q×1 field values. |

The default regular-grid interpolation method is `"linear"`. The default scattered method is `"nearest"`. Axes, coordinates and stored coefficients must be finite. Grid axes must be strictly monotone (increasing or decreasing) and scattered sites distinct.

## One-dimensional curves

- `"linear"`: piecewise linear.
- `"nearest"`: the closest sample.
- `"spline"` or `"cubic"`: not-a-knot cubic spline.
- `"natural"` or `"natural_spline"`: cubic spline with zero endpoint second derivatives.
- `"periodic"` or `"periodic_cubic"`: cyclic cubic spline with matching endpoint values and derivatives.
- `"pchip"`: monotone shape-preserving cubic Hermite interpolation.
- `"akima"` and `"makima"`: Akima and modified Akima piecewise cubic Hermite interpolation.

With a cubic spline, the segments agree in their first and second derivatives at internal knots. For periodic cubic interpolation, the repeated endpoint value must also agree and the solution's first and second derivatives join at the period seam. PCHIP selects shape-preserving slopes on each interval, whereas Akima methods use local slope weights.

```p
matrix x=[0,1,2,3];
matrix y=[0,1,8,27];
matrix q=[0.5,1.5,2.5];
matrix result=interp1(x,y,q,"spline");
assert(norm(result-[0.125,3.375,15.625],"fro")<1e-12);
```

### Boundary handling

For nonperiodic grid methods, omit the boundary argument for `"error"`. Select `"clamp"` to evaluate out-of-range coordinates at the first or last knot, or `"extrap"` to extend the endpoint piece. Periodic cubic interpolation defaults to wrapping queries by the period defined between the first and last knot.

For a periodic spline, supply at least four knots, including the repeated endpoint. Use two equal endpoint values separated by the period. Nonperiodic methods can use one or two knots, producing constant or linear interpolation where applicable. A three-point not-a-knot spline is a quadratic. For example:

```p
matrix t=[0,1,2,3,4];
matrix u=[0,1,0,-1,0];
assert(abs(interp1(t,u,0.5,"periodic")-interp1(t,u,4.5,"periodic"))<1e-12);
```

## Multidimensional regular grids

Each axis is an independent strictly monotone vector, in increasing or decreasing sample order. For `interp2`, rows correspond to y and columns to x. For flattened samples, x changes fastest, then y, z and following axes. A typed tensor follows axis order. The general-dimensional query supports between two and sixteen axes.

```p
matrix x=[0,1,2];
matrix y=[0,2];
matrix v=[0,2,4;6,8,10]; % f(x,y)=2*x+3*y
matrix paired=interp2(x,y,v,[0.5,1.5],[1,0]);
assert(norm(paired-[4,3],"fro")<1e-12);
matrix line=interp2(x,y,v,[0,1,2],1);
```

The last call broadcasts the scalar y coordinate. For `interpnd`, the real coordinate columns specify the axis order of the tuple and each row is one query point.

```p
matrix a=[0,1];
matrix v=[0,1,2,3,4,5,6,7];
matrix q=[0.2,0.3,0.4;1,1,1];
matrix result=interpnd((a,a,a),v,q);
assert(norm(result-[2.4;7],"fro")<1e-12);
```

Multilinear and nearest methods operate on the Cartesian product of the coordinate axes. Cubic interpolation can be applied separably in axis order, requiring suitable sample counts in each direction. PCHIP and Akima are nonlinear in the data and the separable result can depend on that order. Periodic interpolation requires matching values at repeated endpoints for each periodically interpolated axis.

## Scattered observations

Supply a real site matrix with one point per row. Nearest, IDW and RBF support one to sixteen coordinate dimensions. Methods use Euclidean distances in the chosen coordinate system, so consider meaningful rescaling before interpolation if the axes are expressed in different units.

| Method | Properties |
| --- | --- |
| `"nearest"` | Select the nearest observed site, including outside the convex hull. |
| `"linear"` | Piecewise-affine interpolation within the convex hull of sites spanning two or three dimensions (up to 4096 sites). The optional `"nearest"` boundary policy evaluates exterior queries by nearest-neighbour fallback. |
| `"idw"` | Inverse-distance weighting in positive distance power. The option `power=2` is the default. Exact observations take precedence at their sites. |
| `"rbf"` | Gaussian radial-basis fitting. Shape is a positive kernel parameter after uniform coordinate normalization. Default `shape=1`, `smoothing=0`. RBF supports up to 512 sites and checks the numerical conditioning of the fitting system. Positive smoothing regularizes the fit and can produce different fitted values at observed sites. |

```p
matrix sites=[0,0;1,0;0,1];
matrix samples=[1;3;4];
matrix interpolated=scatteredinterp(sites,samples,[0.25,0.5],"linear");
assert(abs(interpolated(1)-3)<1e-12);
matrix fitted=scatteredinterp(sites,samples,sites,"rbf",options(shape=1,smoothing=0.1));
```

For nearest, IDW and RBF, omit the boundary argument. For RBF smoothing, evaluate predictive error using independent data or a validation strategy appropriate to the model.

## Algebra-valued observations

Supply the algebra values directly, with the same algebra schema for the complete sample array. The independent coordinates are real. Studio interpolates every real basis coefficient and reconstructs the field using its algebra schema. For explicit complex tensor or series samples a scalar query returns an explicit complex scalar, and a matrix of queries returns a complex algebra-valued matrix.

```p
pentarnion p=interp1([0,1],[i,j],0.25);
assert(norm2(p-(0.75*i+0.25*j))<1e-24);

algebra L=builtin_algebra("lie_so3");
element<L> q=interp1([0,1],[L.x,L.y],0.5);
assert(algebra_norm(q-(0.5*L.x+0.5*L.y))<1e-12);
```

This uses the real vector-space structure of finite-dimensional algebras, so associativity and the existence of a multiplicative identity are unnecessary. Imported multiplication tables are supported. For methods that are linear in the observation values, the real interpolation weights are basis-independent. The coordinatewise slope selection of PCHIP and Akima depends on the declared basis. Interpolation of rotations, unit elements, constrained states or manifold trajectories requires additional property-preserving methods defined for those geometries.

## Examples

The [interpolation example collection](../examples/interpolation/) has four project manifests and seven scripts with numerical assertions. It covers polynomial reproduction, shape preservation, periodic continuity, 2D to 4D grids, scattered interpolation, radial-basis smoothing and generic algebra-valued data.

For least-squares fitting of a parameterised model, see `curvefit`, `lsqfit` and the Optimisation and Statistics toolboxes. For interpolation of a stored ODE solution with the solver's dense output, see `deval` in Help.
