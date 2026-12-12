# Unstructured 3D volume FEM

The certified P2 solver also admits affine anisotropic diffusion whose
exact vertex matrices are positive definite. It integrates the weighted
polynomial error estimator directly and checks mixed natural fluxes for
the physical flux. [Contract](../specs/certified_tetra_fem_v0_2.txt) ·
[Affine program and worksheet](../examples/pdes-and-finite-elements/certified-affine-diffusion-fem) ·
[Pure Neumann program and worksheet](../examples/pdes-and-finite-elements/certified-neumann-gauge-fem) ·
[Prager–Synge method for symmetric diffusion tensors](https://www.math.purdue.edu/~caiz/pdf-paper/2021CaHeZh.pdf)

Use `physical_flux` for a polynomial flux of total degree at most five
and optionally `forcing_polynomial` to verify a separately specified
load of degree at most four. With affine tensor diffusion the verifier
integrates a polynomial upper bound built from the exact inverse tensors
at the tetrahedron vertices. With `diffusion_quadratic`, Studio applies
the same calculation to the degree-two Bernstein control tensors of each
cell. A positive-definite tensor may require a finer input partition
for this sufficient positivity test. [Quartic forcing program and worksheet](../examples/pdes-and-finite-elements/certified-physical-flux-fem) · [Quadratic diffusion program and worksheet](../examples/pdes-and-finite-elements/certified-quadratic-diffusion-fem)

Use `femsolve3(vertices,tetrahedra,@forcing[,options(...)])` for the scalar
elliptic problem `-diffusion*Laplacian(u) + reaction*u = f`. Each vertex
row is `[x,y,z]`. Each tetrahedron row lists four distinct one-based vertex
indices. Use straight-sided conforming tetrahedra and no spare vertices.
MFEM uses scalar H1 elements of orders one through three. The native
forcing callback takes three real coordinates, followed by any fixed
parameters passed in `options(parameters=...)`.

The solver derives exterior triangles from cell incidence. The optional
`boundary` matrix assigns group IDs with rows `[v1,v2,v3,group]`.
Triangle vertex order is immaterial in this matrix. Unlisted exterior
triangles have group 1. By default all exterior groups receive the same
Dirichlet value. Use `dirichlet_groups` to select a group or vector of
groups. The `dirichlet` option supplies a constant or native callback
and defaults to zero. Use `dirichlet_groups=0` for an all-natural
boundary with positive reaction.

Use `neumann_flux` rows `[group,flux]` for constant outward fluxes on
natural groups. Here flux is the diffusion coefficient times the
outward normal derivative. Natural groups without supplied data have
zero flux. If reaction is zero, every connected component must contain
an essential boundary group.

The result contains one-based `tetrahedra`, oriented exterior
`boundary_faces` with their original group IDs, `mesh_vertices`, and
scalar finite element values at three-coordinate `dof_coordinates`.
`max_cell_width` is the longest tetrahedral edge. The linear system
residual is recomputed after solving. Pass `exact=@reference` to
request an L2 error evaluated by tetrahedral quadrature.

The volume path handles up to 16,384 tetrahedra and 100,000 degrees of
freedom, subject to the shared work and storage limits and the per-call
budgets. It checks vertex IDs, local cell quality, incident face
orientation and exterior-manifold connectivity. Inputs must already
describe a conforming domain with no intersecting or overlapping
nonadjacent cells. The solver does not generate or repair a mesh.
Curved cells, varying Neumann data and mixed vector-valued spaces are
outside this overload.

The program and worksheet examples recover a quadratic solution on an
irregular tetrahedral split, then impose an exact nonzero flux on a
sloping tagged boundary face.
[Example project](../examples/pdes-and-finite-elements/unstructured-volume-fem)

For P1 errors and refinement, see
[residual-driven tetrahedral refinement](adaptive-tetrahedral-fem.md).
