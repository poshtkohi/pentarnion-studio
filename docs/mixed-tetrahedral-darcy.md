# Mixed tetrahedral Darcy elements

Use `femsolve3_darcy(vertices,tetrahedra,@source[,options(...)])` for
the scalar-pressure and vector-flux system
`J=-A*grad(p)`, `div(J)=f` on a conforming, straight-sided tetrahedral
mesh. Each vertex row is `[x,y,z]` and each cell has four distinct one-based
indices. The positive scalar constant `diffusion` is (A) and defaults to one.

The pressure is piecewise constant in the `P0` space. The physical vector
flux uses the lowest-order Raviart–Thomas `RT0` space. Its basis has a
single shared oriented flux integral on every face. The pressure equation
balances the sum of outward face integrals against the source integral
in each cell.

The source is a native real callback of `x,y,z` with optional trailing
`parameters`. The existing tetrahedral `boundary` and `dirichlet_groups`
options select the pressure faces. `dirichlet` is a scalar pressure value
and defaults to zero. The remaining faces accept constant outward flux
rows `[group,flux_density]` in `neumann_flux` with zero as the default.
Every connected component needs a pressure face.

`pressure` and `dof_coordinates` give the pressure and locations of the
cell centroids. Each row of `flux_coefficients` is `[a_x,a_y,a_z,b]` for
the physical field `J(x)=a+b*x` on the matching tetrahedron. In
`face_vertices` each triple is in ascending vertex order.
`face_flux` uses the normal from that orientation, so a boundary value
need not have the sign of the outward normal. `cell_balance` measures the
outward flux sum minus the quadrature source integral.

Studio checks face orientations exactly using the represented vertices.
It evaluates the local constitutive integrals analytically and converts
them to binary64 for a direct pivoted solve with an independently
recomputed residual. Forcing uses degree-six quadrature. This solver
reports numerical evidence and local conservation for the discrete load.
It supports constant isotropic diffusion, up to 64 affine tetrahedra and
constant boundary values. The mesh input must exclude nonadjacent
intersections. The separate `femsolve3_certified` operation provides
the adaptive energy certificate.

[Program and worksheet](../examples/pdes-and-finite-elements/mixed-tetrahedral-darcy) ·
[Mixed finite-element residual estimates on simplicial meshes](https://epubs.siam.org/doi/10.1137/060653184)
