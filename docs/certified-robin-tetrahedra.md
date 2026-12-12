# Certified positive Robin boundary conditions

Give `robin=[group,beta,g;...]` to `femsolve3_certified` to prescribe
`n·A grad(u) + beta*u = g` on selected exterior groups. Each group
must consist of straight triangular faces with exactly axis-aligned
normals. Group IDs must be distinct from explicit Neumann and
Dirichlet groups. Each Robin row gives a strictly positive constant
coefficient `beta` and a finite constant `g`. Other nonessential
groups use the general constant Neumann contract.

Use `reaction_affine`, an independent `forcing_polynomial` and a
global polynomial `physical_flux`. Either quadratic or cubic H1
tetrahedra can be used. Dirichlet data may be prescribed as a constant
on the remaining tagged essential faces. The solver assembles the
Robin trace mass term and the boundary load with the same coefficients
used in the verifier.

The error energy contains the domain gradient and weighted reaction
terms plus the boundary term `integral(beta*e^2)` on Robin faces.
In addition to the volume flux and reaction residuals, the verifier
integrates `(g - n·J - beta*v)^2 / beta` on each Robin face, with
`v` the reconstructed conforming finite-element field and `J`
the global flux witness. A Cauchy–Schwarz estimate in the energy
pairing gives a bound from the sum of these squared residual norms.
The exact dyadic vertices give each permitted triangular face a
rational area factor. The verifier maps the trace to the reference
triangle and integrates the squared polynomial exactly. It adds each
face contribution to its adjacent cell before taking the outward-rounded
square roots used by the adaptive solver.

The example has exact solution `u=1` with `c(x)=1+x`. Its supplied
unit flux points in the positive z direction. It contributes `1/6`
to the squared volume bound and `1/4` to the squared boundary bound
at z=0. The resulting certified bound is close to `sqrt(5/12)`.

[Program and worksheet](../examples/pdes-and-finite-elements/certified-robin-tetrahedra) ·
[MFEM Robin weak form](https://mfem.org/fem_bc/) ·
[Functional reaction–diffusion estimates](https://numdam.org/articles/10.1016/j.crma.2006.06.024/)
