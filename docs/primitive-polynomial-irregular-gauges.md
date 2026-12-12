# Primitive polynomial gauges at irregular poles

Set `rational_graph=1` in
`symadvanced("irregular_riccati_connection", coefficients, options(...))`
to extend the two-dimensional polynomial graph search to rational
coordinate charts. The operation uses four exact coefficient rows
for \(a,b,c,d\) of \(Y'=A(u)Y\), in ascending degree. Input
degrees are at most seven. `rays` and `bridge` set the sector
directions and finite contour in the reciprocal coordinate \(u=1/z\).

The search looks for coprime polynomials \(p,q\) with polynomial
\(\lambda\) satisfying \(A(p,q)^{\mathsf T}-(p',q')^{\mathsf T}
=\lambda(p,q)^{\mathsf T}\). In a chart with \(b\ne0\), set
\(h=d-a\), \(s=bq/p-h/2\) and \(L=\lambda-\operatorname{tr}(A)/2\).
The scalar equation gives \(s=L+p'/p\), and
\[
 b p''+(2bL-b')p'+\Xi p=0,\qquad
 \Xi=bL^2+bL'-b'L-\bigl(b^2c+bh^2/4+b'h/2-bh'/2\bigr).
\]
For nonzero \(L\), the square head of the rational Riccati equation
determines both possibilities for \(L\). Once \(L\) is fixed, the
highest-degree coefficient of the scalar equation determines the
degree of a nonconstant monic \(p\). Each lower coefficient then
follows from a triangular recurrence. The other component is
\(q=(p'+(\lambda-a)p)/b\) when that quotient is polynomial.

The kernel verifies both original vector equations and the exact
Bézout identity. It completes the vector to a unimodular polynomial
matrix \(T\) and verifies \(AT-T'=TB\) with upper-triangular \(B\).
`gauge_basis` gives the coefficients of \(T_{11},T_{12},T_{21},T_{22}\)
as four rows in the input coordinates. `vector_degree` reports
the maximum degree of the two entries in its first column. Both
component degrees are limited to 128. A zero square head can remain
unresolved. The original polynomial-graph search still handles
constant denominators.

A verified basis can be returned without sector bounds. The numerical
stage requires common decay on both rays for the active upper coupling
and bounds the diagonal primitive degrees by eight and the coupling
degree by fifteen. When `outcome == "enclosed"`, `value`
contains the connection for the sector frames \(T(u)E(u)W_\theta(u)\).

The [script](../examples/symbolic-calculus-and-series/primitive-polynomial-irregular-gauges/certify-rational-chart-gauge.p)
and [worksheet](../examples/symbolic-calculus-and-series/primitive-polynomial-irregular-gauges/certify-rational-chart-gauge.pw)
recover a vector \((u,u+1)^{\mathsf T}\) and certify its Gaussian
connection coefficient \(\sqrt\pi\).
