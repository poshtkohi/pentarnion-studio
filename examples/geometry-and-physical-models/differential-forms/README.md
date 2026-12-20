# Real differential forms and Laplace-Beltrami

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`wedge-hodge-and-exterior-derivative.p`](wedge-hodge-and-exterior-derivative.p) | Real covariant forms in explicit coordinates; coefficients are lexicographic. |
| [`sphere-laplace-beltrami.p`](sphere-laplace-beltrami.p) | Evaluate geometric quantities in a coordinate chart with `chartgeometry`. |

## Project notes

dform(n,k,coefficients\[,options(metric=G,orientation=1)\]) creates a constant real k-form, n=1..8. The SPD metric and orientation are explicit. Coefficients use lexicographically ordered increasing tuples: for n=4,k=2 the order is (1,2),(1,3),(1,4),(2,3),(2,4),(3,4). Degree-zero forms have one coefficient.

formfield(@fn,point,k\[,options(parameters=...,metric=G,orientation=1)\]) compiles a pure real/tuple coefficient function to the native cache and obtains its value/Jacobian/Hessian analytically. Trailing parameters are runtime data. wedge, exteriord and hodge operate on typed form records. exteriord consumes one known derivative order; d(d(f)) uses the generated Hessian. Constant forms have known zero jets. Inputs to pointwise products must share metric, orientation and nonconstant evaluation point.

The Hodge star uses the supplied pointwise real SPD metric. For dynamic fields its output has no derivative jets: exteriord(hodge(dynamic\_field)) is rejected, because variable-metric derivatives have not been supplied. This prevents an incorrect implicit assumption of constant metric. General differential forms on arbitrary manifolds, indefinite/complex metrics and Pentarnion-valued wedge products are not included by this explicitly real API.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
