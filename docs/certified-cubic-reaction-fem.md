# Certified cubic tetrahedra and Raviart–Thomas flux reconstruction

`femsolve3_certified(..., options(order=3,...))` uses conforming cubic
Lagrange tetrahedra. The certificate reads the computed DOF values as
exact dyadics and reconstructs the polynomial on the canonical
equispaced barycentric lattice. It checks that vertex, edge and face DOFs
agree over the mesh and verifies the prescribed trace on every essential face.
The numerical finite-element assembly and solve use binary64. The reported
bound applies to the exact polynomial reconstructed from the returned data.
The default order remains two.

Use `reaction_affine=[c0,cx,cy,cz]` to solve
`-div(A*grad(u)) + c(x)*u = f` with a positive affine reaction.
Supply `forcing_polynomial` as independent rows `[px,py,pz,f]`
of total degree up to four, and supply a polynomial flux or gradient
witness in the usual format. Omit `reaction` and `equilibrated_state`.
The exact vertex positivity check proves positivity throughout each affine
tetrahedron. This supports full Dirichlet, mixed constant Dirichlet and
Neumann, and all-natural boundaries with positive reaction.

For the conforming reconstructed field `v` and a physical witness `J`,
the energy error squared is bounded by the integral of
`(J-A*grad(v))^T*inverse(A)*(J-A*grad(v)) + (f+div(J)-c*v)^2/c`.
The verifier checks the natural trace of the witness and integrates
rational polynomials exactly. Convexity bounds `1/c` by the barycentric
interpolant of the vertex reciprocals. The cell and global bounds round
outward. The adaptive estimator marks using these bounds.

With `physical_flux` and `reaction_affine`, set `rt0_flux=1` to
build an alternative physical witness in the lowest-order
Raviart–Thomas `H(div)` space. Each cell has a vector field `a+b*x`.
Its four face integrals are reconstructed from the exact outward face
moments of the supplied polynomial and verified independently. Opposite
orientations give common interior normal traces. On natural faces
the reconstruction preserves the verified constant flux. The divergence
`3*b` enters the local residual for the independent load.
`rt0_coefficients` contains four binary64 preview columns in the order
`[a_x,a_y,a_z,b]`, using the returned tetrahedron order. This mixed
certificate representation uses a supplied polynomial flux witness.

The approach assumes a conforming input mesh with straight-sided,
nonoverlapping tetrahedra and exact dyadic midpoint refinement. It
uses a fixed order for all cells in one run. The bound may be conservative,
especially when the supplied flux witness has a large residual or the
reciprocal envelope is loose.

[Program and worksheet](../examples/pdes-and-finite-elements/certified-cubic-reaction-fem) ·
[Functional reaction–diffusion error estimates](https://comptes-rendus.academie-sciences.fr/mathematique/articles/10.1016/j.crma.2006.06.024/) ·
[MFEM conforming tetrahedral element](https://docs.mfem.org/4.10/classmfem_1_1H1__TetrahedronElement.html)
