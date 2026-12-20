# Compiled charts, curvature and geodesics

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`plane_cylinder_sphere.p`](plane_cylinder_sphere.p) | Compiled charts; metrics are explicitly induced by the Euclidean embedding. |
| [`great_circle_transport.p`](great_circle_transport.p) | Native RK4 of the chart Levi-Civita equations with compiled AD2 derivatives. |
| [`pentarnion_sphere_chart.p`](pentarnion_sphere_chart.p) | An isometric sphere embedding using all five Pentarnion coefficients. |

## Project notes

Run `plane_cylinder_sphere.p`, `great_circle_transport.p`, or `pentarnion_sphere_chart.p`. Charts take two real parameters (u,v) and optional trailing runtime parameters. They return 2..5 real scalar outputs, or one Pentarnion whose coefficient order is (1,i,j,k,ell). Compiler AD2 generates the first/second real derivatives in the cached native callback. Changed points, radii or numerical options reuse a body. The optional lazy module penta\_geometry performs the geometry and path integration. It is Qt-free; the existing sampled plotting/curvegeometry APIs are preserved.

chartgeometry(embedding,\[u,v\],options(metric="euclidean",parameters=...)) chooses g\_ab=sum\_mu (d\_a X\_mu)(d\_b X\_mu). This explicitly chosen Euclidean inner product is independent of Pentarnion multiplication. gamma alone does not change that metric or prove a curvature change. Results include point, tangent D-by-2, metric/inverse\_metric 2-by-2, christoffel 2-by-4, riemann 4-by-4, ricci 2-by-2, gaussian\_curvature, scalar\_curvature=2K, and area\_density=sqrt(det(g)). Connection rows are upper index a; columns are lower pairs (11,12,21,22). Riemann flattening rows=(a,b), columns=(c,d), with R^a\_bcd=K(delta^a\_c\*g\_bd-delta^a\_d\*g\_bc), Ric\_bd=sum\_a R^a\_bad. Tensor positions in matrices use ordinary one-based indexing. For induced geometry, second\_fundamental is the normal-vector-valued B\_ab, D-by-4; mean\_curvature\_vector=(1/2)g^ab B\_ab is orientation-independent as a vector. For a sphere it points inward with this convention. Tangent/normal projectors are D-by-D and preserve the full D-2 normal space; no single normal is invented in codimension greater than one.

A native metric callback may instead return (E,F,G), i.e. g=\[\[E,F\],\[F,G\]\], with metric\_parameters as its separate trailing bindings. Its compiled AD2 derivatives give intrinsic Levi-Civita curvature. extrinsic\_available=0 in this case, and no second\_fundamental/mean\_curvature\_vector is returned: these cannot be inferred from an independently supplied metric. Tangent/normal projectors still refer to the display embedding's Euclidean tangent space, not to a hidden metric choice. Positive definiteness and immersion are checked; metric\_tolerance=1e-12 is the minimum relative eigenvalue ratio, and degenerate/polar chart points fail clearly.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
