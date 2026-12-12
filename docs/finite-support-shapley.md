# Exact Shapley effects for dependent finite inputs

Use `symadvanced("shapley_finite",X,options(weights=w,response=y))`
for a tabulated scalar response on a finite joint distribution.
Each row of `X` gives one combination of input coordinates, with
matching weights `w` and responses `y` as columns. Use exact
rational data, for example with `symexactmatrix`. The weights may
be unnormalized. Zero-weight rows carry no probability mass.
Identical positive-mass input rows must have the same response
and are merged by adding their weights.

For an input subset, rows with equal values in the subset form a
group. The solver computes the exact group masses and conditional
means. The explained variance is the weighted variance of those
means. The contribution of each input is its average increase in
explained variance over all input orderings. The solver checks the
empty and full subsets, every subset marginal increase, and the
exact variance sum.

- `effects` contains normalized fractions in input order.
- `variance_contributions` gives contributions in squared response
  units. Their exact sum is `response_variance`.
- `response_mean` and `response_variance` describe the supplied joint
  distribution.
- A response constant on the positive-mass support gives zero
  variance and zero contributions. The normalized effects are
  undefined and `has_effects=0`.

The implementation accepts up to 256 rows and 12 inputs. The
number of conditional subsets grows exponentially, and the exact
work and coefficient limits apply. A nonconstant response uses
all subsets. A predictor can receive a positive attribution even
when the response formula does not use it directly, because it
can carry information about other inputs. The attribution
describes the supplied joint law and response.

The example checks the exact allocations 7/8 and 1/8 for a binary
response with a correlated proxy. It also checks a nonlinear
interaction supplied as a response table.

[Program and worksheet](../examples/statistics-and-signal-processing/finite-support-shapley)
