# Symbolic calculus with Jacobi elliptic functions

Open `project.pprj` in Studio and run the `jacobi-elliptic` worksheet or script.
Use `penta-run --headless-figures` to collect its plot data without opening a
window. The example verifies the three argument derivatives with a fixed
parameter, checks two squared identities numerically and verifies the limits
at parameter 0 and 1.

Jacobi calls use `jacobisn(u,m)`, `jacobicn(u,m)` and `jacobidn(u,m)` for
real `u` and `0 <= m <= 1`. The second argument is the elliptic parameter
`m = k^2`. Differentiate with respect to the argument while holding the
parameter fixed.

See [Advanced symbolic computation](../../docs/ADVANCED_SYMBOLIC_SUPPORT.md)
for supported operations. The nearby [exact parameter and flow
examples](../exact-parameter-cases-and-flows) demonstrate exact native
parameter-branch analysis and verification of a supplied trajectory.
