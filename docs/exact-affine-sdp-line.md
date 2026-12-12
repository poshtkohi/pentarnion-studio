# Exact one-variable semidefinite optimization

Use `sympoly("affine_sdp_line",A,[t],options(objective=c,bits=32))`
to minimize `c*t` subject to a real symmetric affine matrix
`A(t)` being positive semidefinite. Give one exact real symbol
in a symbolic column, and a rational polynomial matrix of
order one to four. The objective coefficient defaults to one.
The root isolation width is at most 2 to the power `-bits`;
`bits` accepts 8 through 80. The bounds on the optimum are scaled
by the absolute objective coefficient.

Studio constructs every principal minor as a rational polynomial.
The roots of their square-free least common multiple partition
the real line. Each open interval is checked at a rational sample.
At an algebraic endpoint, Sturm counts determine which minors
vanish inside its isolating interval. The signs of the remaining
minors follow from a rational endpoint of that interval.
Positive semidefiniteness is equivalent to all principal minors
being nonnegative. Convexity and closedness give independent
consistency checks on the feasible cells.
[Semidefinite programming](https://web.stanford.edu/~boyd/papers/sdp)

`feasible_kind` reports the empty set, a singleton, a closed
interval, a closed ray or the entire line. `solution_status`
distinguishes finite minima, a constant objective, infeasibility
and unboundedness below. For a finite minimum, `value` is a
two-entry exact rational interval enclosing it. `data` retains
the endpoint defining polynomial and isolating box, and the
principal-minor sign vector for each cell. If the exact solver
reaches a resource limit, the report leaves coverage unresolved.

[Program and worksheet](../examples/optimization-and-control/exact-affine-sdp-line)


## Quartic sum-of-squares certificates

Use `sympoly("quartic_sos",f,[x],options(bits=32))` for exact rational
univariate polynomials of degree at most four. Every Gram representation
on the basis `[1,x,x^2]` has the symmetric form

```text
[c0,    c1/2,     s    ]
[c1/2,  c2 − 2s,  c3/2 ]
[s,     c3/2,     c4   ]
```

The same exact affine semidefinite solver classifies this pencil.
A feasible Gram matrix proves global nonnegativity. The converse
holds for univariate polynomials, so complete infeasibility proves
that the polynomial takes a negative value. [Gram representation of
sum-of-squares polynomials](https://arxiv.org/abs/1310.4716)

When `rational_gram=1`, `value` gives a rational feasible matrix
whose principal minors and polynomial identity were checked again.
For a singleton supported only by the algebraic feasibility proof,
the Gram pencil and the isolated parameter remain in `data`.
`sos_status` reports `verified_sos` or `not_nonnegative` once
the complete feasible set has been proved.

[Quartic program and worksheet](../examples/optimization-and-control/certified-quartic-squares)
