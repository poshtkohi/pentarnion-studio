# Exact connecting orbits with a compactified time coordinate

Use `sympoly("verify_rational_connection",F,X,options(parameter=s,path=P,rate=k))`
with one to four autonomous polynomial equations in the declared real
states `X` and an exact rational path `P(s)`. The optional positive rational
rate `k` defaults to one.

The time coordinate is `s(t)=1/(1+exp(-k*t))`. It maps the entire real time
axis onto `0<s<1` and satisfies `ds/dt=k*s*(1-s)`. The native kernel checks
that the path and its original denominator conditions are valid on the
closed parameter interval. It verifies the rational identity
`F(P(s))=k*s*(1-s)*dP/ds` and independently substitutes both endpoint limits
into the original field. The endpoint columns of `value` are `P(0)` and
`P(1)`. A nonconstant path with equal endpoint equilibria is homoclinic.
Distinct endpoint equilibria give a heteroclinic orbit. For planar flows
the result also reports whether each endpoint's linearization has negative
determinant, which certifies a saddle.

The field has total degree at most eight. Path numerator and denominator
degrees are at most 16. Exact Sturm checks cover source guards in the path
parameter up to degree 32. A rejected path gives its checked reason and
leaves the existence of other paths open. This operation verifies supplied
paths. It does not search for a connecting orbit by solving a BVP.

The example proves an exact planar Duffing homoclinic loop and a logistic
heteroclinic front. It also checks that changing the declared rate rejects
the otherwise correct homoclinic path.

[Rational-path program and worksheet](../examples/validated-dynamics/exact-connecting-orbits)

## Affine segments between supplied equilibria

Use `sympoly("certify_affine_connection",F,X,options(start=A,finish=B,parameter=s))`
with one to eight exact autonomous polynomial equations and two distinct
rational equilibrium points. Each endpoint is a column in state order.
The optional `parameter` is a declared real symbol independent of the
state symbols. Studio creates a fresh segment parameter when omitted.

The kernel constructs $P(s)=A+s(B-A)$ and derives a scalar polynomial
speed $q(s)$ from a nonzero component of $B-A$. It checks every component
of $F(P(s))=(B-A)q(s)$ and verifies both endpoint equilibria. The field
supports total degree up to 32.

An exact Sturm count on the endpoint-deflated polynomial detects all
interior equilibria, including roots of even multiplicity. If there are
none and the speed is nonzero, the midpoint sign fixes the orientation.
The polynomial speed has a zero of positive integer order at each end.
The integral of $1/q(s)$ diverges at both ends, so the solution covers
the open segment in all real physical time and tends to the endpoints
as $t\to-\infty$ and $t\to+\infty$.

For `outcome="verified"`, the two columns of `value` are the past and
future equilibria. `direction` gives the orientation of the supplied
segment, with values `1` for start to finish and `-1` for the reverse.
`segment_path` and `segment_speed` give the exact path and speed in
`segment_parameter`. `start_vanishing_order` and
`finish_vanishing_order` refer to the supplied endpoint order. If
`outcome="interior_equilibrium"`, `interior_equilibria` counts distinct
roots and the supplied endpoints are separated. A stationary segment,
failed tangency, or bad endpoint is reported separately. The coverage
concerns the specified segment between the two equilibria.

[Affine-segment program and worksheet](../examples/validated-dynamics/affine-heteroclinic-connection)