# Quantified real parameter regions

Use `symfeasible(P,options(),options(parameter=x,exists=y))` to find the
real values of `x` for which at least one real `y` satisfies `P`. Use
`forall=y` to require the predicate at every real value of `y`. The
second argument accepts the ordinary named bindings, so any additional
symbols must be bound there before projection. The free and quantified
coordinates must be distinct declared exact real symbols.

Two quantifiers use explicit nesting.
`options(parameter=x,outer=options(forall=y),inner=options(exists=z))`
computes the projected set for `forall y exists z P(x,y,z)` in that order.
Both quantifiers range over the whole real line. For a restricted
existential domain, conjoin its exact inequalities. For a restricted
universal domain, use a disjunction with the negated domain predicate.

The native FLINT backend works from exact rational polynomial comparisons
and Boolean combinations. It partitions the free axis into points and
open intervals, lifts each cell to sign-invariant stacks, and folds
quantifiers from innermost to outermost. It coalesces consecutive true
cells into connected intervals and keeps isolated true points. Exact
endpoints keep their rational value or an isolating bracket and
polynomial. The report contains an exact representative of every
reported connected region and the underlying sign-cell proof.

- `projection_complete` is one when all projected cells have decided
  truth or certified undefinedness. `regions` is a readable interval
  union, and `region_count` counts the reported true components. If
  cells are unresolved, the reported pieces cover only the proved true
  cells and may be pieces of larger connected components.
- `data` retains the region endpoints and samples, projected cell
  truth, lifted signs and any intermediate quantifier folds. A missing
  endpoint denotes an infinite bound. `satisfying_cells`, `undefined_cells`
  and `unresolved_cells` refer to the projected parameter cells.
- `region_samples` has two numerical columns for display. The first
  is a rounded location for a representative of the cell. The second
  is 1 for true, 0 for false, -1 for unresolved and -2 for undefined.
  Samples outside finite binary64 range are omitted from the chart.
  The exact evidence stays in `data`.

Source pole guards are retained. An existential assertion is true if a
lifted cell is true. A universal assertion is false if a lifted cell is
false. With no decisive cell, unresolved evidence takes precedence
over undefinedness. A pole prevents a universally true claim where
the original predicate is undefined. Use `defined` and Boolean
operations to express the intended treatment of excluded points.

One quantifier uses the bivariate CAD, which supports numerator and
denominator total degree at most six. Two quantifiers use the ordered
trivariate CAD, which requires the innermost coordinate to have degree
at most two in each input polynomial and guard. The projected
bivariate polynomials must satisfy the same degree cap. The documented
bounds on factors, roots, cells and work also apply. Inputs outside
these bounds may return `unknown`. The available classes are described
in [two-variable feasibility](certified-bivariate-feasibility.md) and
[three-variable feasibility](certified-trivariate-feasibility.md).

## Two free parameters

Use a vector of two distinct free symbols and one quantified symbol.

```text
syms x y z real;
record sphere=sympredicate("eq",x^2+y^2+z^2,1);
record disk=symfeasible(sphere,options(),options(parameters=[x;y],exists=z));
assert(disk.projection_complete==1 && disk.region_connectivity_complete==1);
assert(disk.region_count==1);
display(disk.region_samples);
```

This call projects the unit sphere to the closed unit disk. In this mode
`region_samples` has three columns for the two plotting coordinates and
projected truth. `data.base_partition` holds the exact parameter cells.
`data.regions` lists the cells in each connected component with an exact
representative sample. `data.adjacency` records certified closure incidences
across critical parameter sections. It distinguishes finite limits from
branches that escape to infinity.

When the closure checks exhaust their work budget, `projection_complete`
can remain true while `region_connectivity_complete` is false. In that case
`region_count` counts the connected pieces proved so far. Planar projection
uses the same ordered trivariate CAD bounds as two nested quantifiers.

[Program and worksheet](../examples/symbolic-polynomials-and-ideals/quantified-real-parameter-regions)
