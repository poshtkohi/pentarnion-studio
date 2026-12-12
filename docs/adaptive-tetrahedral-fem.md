# Residual-driven refinement of tetrahedral volume meshes

Add `adaptive_tolerance` to the unstructured `femsolve3` options to
build a sequence of conforming refinements for scalar affine-tetrahedron
P1 problems. The positive tolerance is absolute in the units of the
computed energy residual indicator. `max_refinements` is 0–8 and
defaults to 4. Use 0 to measure the initial mesh alone. `mark_fraction`
defaults to 0.5 and accepts values in (0,1]. `max_elements` caps the
trial and returned meshes at up to 16,384 elements. Its default is
16 times the starting cell count, bounded by Studio's output limits.

Studio integrates the P1 cell residual `f - reaction * u_h` using
positive simplex quadrature. Each interior face contributes the jump in
normal diffusive flux. A natural boundary face measures the residual
against its prescribed constant outward flux. An essential face
contributes the sampled trace mismatch against its prescribed value.
The squared contributions are scaled by cell diameter squared over
diffusion, face diameter over diffusion for flux residuals, or
diffusion over face diameter for trace mismatch. The global indicator
is the square root of their sum. See the
[MFEM GridFunction quadrature interface](https://docs.mfem.org/4.10/classmfem_1_1GridFunction.html).

The marked cells carry at least the requested fraction of the squared
indicator. Studio bisects their longest edges and propagates each
midpoint through all incident tetrahedra and exterior triangles.
Unmarked cells split when needed for conformity. Each exterior child
inherits its original group ID. The trial mesh is accepted only when
its complete shared-edge refinement fits the element cap.

`adaptive_status` reports `tolerance_reached`, `refinement_limit`,
`element_limit` or `linear_failure`. A refinement or element limit
returns the last solved conforming mesh. Check `has_adaptive_indicator`
before reading `cell_indicators` or interpreting `adaptive_indicator`.
The history columns are element count, degrees of freedom, marked cell
count for the attempted next pass, indicator availability, global
indicator, linear convergence, reference L² error, and relative
linear residual. With `exact=@callback`, the L² column is a separate
quadrature diagnostic at each level. The final `refinement_cycles`
counts completed mesh refinements.

The indicator depends on sampling, local mesh regularity and
coefficient scales. Use it as a marking and stopping criterion. A
certified error bound would require additional control of the quadrature
and residual estimates. Cancellation or exhaustion of the shared time, memory,
or work allowance propagates a diagnostic. The default once-only
P1–P3 unstructured solve and the Cartesian overload remain available.

[Paired program and worksheet](../examples/pdes-and-finite-elements/adaptive-tetrahedral-volume-fem)
