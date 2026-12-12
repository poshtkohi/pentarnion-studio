# Exact symbolic conditions and piecewise expressions

`sympredicate("lt", x, 1)` constructs a reusable condition. The supported comparisons are `eq`, `ne`, `lt`, `le`, `gt`, and `ge`. An omitted right operand is zero. Use `sympredicate("not", condition)`, `sympredicate("and", a, b)`, or `sympredicate("or", a, b)` to compose conditions. Conjunctions and disjunctions accept up to 16 operands.

`symtruth(condition[, options(...)])` returns the string `true`, `false`, or `unknown`. It proves supported exact signs and comparisons after simultaneous substitution. Missing bindings, unproved conditions, and excluded points can give `unknown`. Boolean composition uses strong Kleene logic, so a false term can settle a conjunction even when another term is unknown. A proven true term can settle a disjunction in the same way.

`sympiecewise(condition, value, ... [, otherwise])` stores ordered exact real scalar branches. `symselect(piecewise[, options(...)])` returns `status`, `branch`, `has_value`, and `value`. Branch indices are one-based. The otherwise branch uses index 0. An unknown earlier condition blocks selection. If all predicates are false, the result uses the otherwise branch or reports `no_match`. A chosen expression that violates its own domain reports `undefined`. An unresolved condition or domain guard yields `unresolved`. Branch values are canonicalized at construction. Specialization evaluates only the selected branch's expression and domain. A successfully chosen symbolic value can retain an unbound variable when its own guards can be verified.

Binding strings and closed exact scalar values retain their exact values. Ordinary real bindings are interpreted as the exact rational behind the stored finite binary64 value. Use `options(x="1/10")` when you intend a mathematical tenth. The operations work with exact real scalar expressions and rely on Studio's bounded symbolic sign engine. General nonlinear feasibility, complex predicates, and conditions tied to arbitrary algebra properties remain open.

Conditional records fit the ordinary workspace persistence format. Each record limits the serialized condition data to 256 KiB, with up to 128 Boolean nodes, depth 16, 128 named symbols, 16 piecewise branches, and 64 guards per scalar. Evaluation uses the native symbolic module's work and cancellation budgets.

The runnable script and worksheet are in [Exact conditional expressions](../examples/symbolic-polynomials-and-ideals/exact-conditional-expressions).

## Exact feasibility of real assumptions

Use <code>symfeasible(condition[, options(...)])</code> to ask whether any
admissible real assignment satisfies a predicate. Exact bindings can specialize free symbols. With one free symbol, the native
implementation uses Sturm root counts to partition the real line at every
numerator, denominator and guard root. It checks signs on each open interval
and isolated root. With two to eight free symbols, the native implementation
uses exact Fourier–Motzkin projection to partition affine signs over real space.
This route accepts affine rational numerators, denominators and domain guards.
Both routes preserve original denominator exclusions, including ones removed by
symbolic cancellation.

The report has status <code>feasible</code> or <code>contradictory</code> for
the supported domain. A feasible report contains a rational witness, a
polynomial and exact interval isolating a real witness, or a verified rational
tuple. The serialized <code>data</code> includes the input predicate, bindings
and sign cells with their truth states. Multivariate reports include the
normalized defining forms in sign-vector order and a rational assignment
keyed by symbol identifier. The <code>names</code> mapping associates
identifiers with source names. The <code>witness</code> text uses source names.

On a cell, an excluded comparison is undefined and existing three-valued
Boolean composition still applies. Contradictory means the partition exhausted
the admissible space without a true or unresolved cell. Unsupported formulas,
including general nonlinear formulas with multiple free symbols and
nonrational functions, return <code>unknown</code>. The univariate route allows
128 distinct numerator and denominator polynomials and degree 32 for the
combined square-free polynomial. The multivariate route allows 24 distinct
nonconstant affine forms, 256 projected constraints and 512 nonempty sign cells.
Both routes enforce native work and cancellation limits.

See the [univariate and multivariate examples](../examples/symbolic-polynomials-and-ideals/symbolic-assumption-feasibility).

### Nonlinear feasibility in a finite box

Pass a third argument to restrict the query to a finite closed box
with bounds for every free symbol after applying the second argument's
bindings. Use `options()` when no bindings are needed. For example:

```text
syms x y real;
record bounds = options(x=options(lower=0, upper=1),
                        y=options(lower=-1, upper=1));
record test = sympredicate("le", x^2-x+y^2+symexact("1/3"));
record report = symfeasible(test, options(), options(box=bounds, max_boxes=128));
display(report.text);
```

Each endpoint is an exact rational or the exact value behind a stored
real number. Use strings or `symexact` for intended decimal fractions.
Box dimensions can be singletons. The native method covers one to four
coordinates, 64 distinct rational polynomials of degree at most 16 and
256 terms per polynomial, and 96-bit initial endpoint numerators and
denominators. Set `max_boxes` from 1 to 512 and `max_depth` from 0 to
24. The defaults are 128 boxes and depth 16.

For each closed subbox, exact rational interval evaluation encloses the
possible signs of numerator, denominator and guard polynomials. This can
exclude all satisfying points, certify undefinedness, or leave cases to
subdivision. A sampled rational witness is checked by exact substitution
in the original predicate and its guards. The serialized report identifies
the input box and retains the classified leaves, including pending leaves
when the search ends. An entirely undefined domain uses evidence
`exact_undefined_box`. All other complete exclusions use
`exact_rational_box_exclusion`. Neither assertion extends beyond the
supplied box. Isolated irrational solutions and other unresolved cases
can remain `unknown`.

[Finite nonlinear feasibility example](../examples/symbolic-polynomials-and-ideals/nonlinear-rational-box-feasibility)

## Domain membership and algebra properties

<code>sympredicate("defined", expression)</code> asks whether an exact real
expression lies within its recorded domain. After specialization to a pole
or another excluded point, the predicate is false. A missing binding can leave
it unknown. For example, use this predicate to select a regular or fallback
branch at the zero of a denominator.

<code>sympredicate("algebra_property", definition, "associative")</code> uses
the immutable algebra definition associated with a declaration or element.
Recognized properties are unital, commutative, associative, alternative,
power_associative, conjugation, positive_metric and division. Exact proofs
and exact rational counterexamples settle a predicate. Numerical evidence,
declarations and incomplete checks remain unknown. A property predicate
carries the algebra hash and the source of its evidence.

Both kinds compose with existing Boolean predicates. The supported rational
feasibility engine can use an exact algebra property with scalar predicates,
and reports unknown when missing evidence prevents a decision. It can still
return an exact feasible witness from a proved disjunct.

See [Algebra-property and domain predicates](../examples/algebra-and-identities/symbolic-algebra-property-predicates).


## Classify an algebra family in one real parameter

<code>sympredicate("algebra_property_family", T, t, "associative")</code>
returns a reusable condition on the declared real symbol <code>t</code>.
Use an exact symbolic coefficient table with <code>d</code> rows and
<code>d*d</code> columns for <code>d</code> from 1 to 5. Column
<code>(left-1)*d+right</code> contains the coefficients of the ordered product
<code>e_left * e_right</code>. Each entry can be an exact rational function
of <code>t</code>. Supported properties are <code>commutative</code>,
<code>associative</code>, <code>alternative</code> and <code>flexible</code>.

The native operation checks the coefficient identities on basis vectors.
It uses polarization for the identities with repeated arguments. It clears
common denominators and computes the exact polynomial for simultaneous
vanishing. Original denominator exclusions stay attached to the condition.
Use <code>symtruth</code> for exact specialization or <code>symfeasible</code>
for a complete supported real sign partition. The predicate composes with
ordinary real conditions and can guard a piecewise expression.

See the [rational algebra family example](../examples/algebra-and-identities/symbolic-algebra-property-family).
