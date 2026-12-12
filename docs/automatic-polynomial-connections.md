# Automatic discovery of curved connections

Call `sympoly("discover_polynomial_connections",F,X,options(...))`
with an unconditional exact real polynomial field and its state column.
The optional `kind` is `"heteroclinic"`, `"homoclinic"` or `"auto"`.
The exact factorizer requires FLINT.

## Heteroclinic graphs

For each eligible state coordinate \(u\), the search checks whether
\(u'=p(u)\) and the other equations have the form \(w'=A(u)w+b(u)\).
It solves \(pH'=AH+b\) by exact linear algebra for a polynomial graph
\(w=H(u)\) of degree at most `graph_degree` (default four, maximum
eight). If the coefficient system has free variables, it tests an exact
particular graph. Set `axis` to restrict the driver axis. Supported
fields have two to five states and total degree at most eight.

The solver substitutes the graph into every original equation. It
factors the scalar speed to discover rational equilibria and checks for
all interior roots, including irrational roots, by Sturm variation.
The sign on each root-free interval fixes the time direction. Positive
integer vanishing orders at both endpoints make the physical travel
time diverge at both ends. Each resulting curved graph therefore gives
a connection for the full real time axis.

## Homoclinic separatrices

For \(x'=y,\ y'=G(x)\) the solver discovers rational saddles
\(x_s\) with \(G'(x_s)>0\), and computes
\(Q(x)=2\int_{x_s}^{x}G(t)\,dt\). It isolates the real energy roots exactly and checks for a simple
turn where \(Q=0\), with \(Q>0\) and no zeros between the
saddle and turn. The positive and negative branches of \(y^2=Q(x)\)
meet at the turn in finite time and approach the saddle in infinite time.

The `connections` report contains the checked paths or energy levels.
The two columns of `value` give the past and future endpoints of the
first verified connection. A result of `no_certificate_found` leaves
other connections unresolved. The search covers the stated graph and
natural Hamiltonian classes with rational driver or saddle equilibria. A turning point
may be irrational. Its defining polynomial, certified isolation
interval and multiplicity appear under `turning_point_isolation`.

[Program and worksheet](../examples/symbolic-calculus-and-series/automatic-polynomial-connections)
